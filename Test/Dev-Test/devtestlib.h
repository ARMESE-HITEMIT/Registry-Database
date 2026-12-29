#include <iostream>
#include <vector>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <numeric>
#include <random>
#include <cstdint>
#include <string>

void benchmark_allocator_only(
    registry_editor_service_local::registry_editor_service_local* p,
    size_t total_ops_step_test = 40'000 // Đổi thành 40'000'000 nếu muốn chạy đủ 40 triệu
) {
    using Clock = std::chrono::high_resolution_clock;
    constexpr size_t STEP = 100;
    constexpr QWORD CHUNK_4KB_PER_100 = 4096 / STEP; // 40 bytes/alloc (~4KB mỗi 100 alloc)

    struct Stat {
        double avg_us = 0.0;
        double med_us = 0.0;
        double p95_us = 0.0;
        double min_us = 0.0;
        double max_us = 0.0;
        double total_ms = 0.0;
    };

    auto calc_stat = [](std::vector<double>& samples_us) -> Stat {
        Stat s{};
        if (samples_us.empty()) return s;
        s.total_ms = std::accumulate(samples_us.begin(), samples_us.end(), 0.0) / 1000.0;
        std::sort(samples_us.begin(), samples_us.end());
        const size_t n = samples_us.size();
        s.min_us = samples_us.front();
        s.max_us = samples_us.back();
        s.med_us = (n % 2 == 1) ? samples_us[n / 2] : 0.5 * (samples_us[n / 2 - 1] + samples_us[n / 2]);
        s.p95_us = samples_us[static_cast<size_t>(0.95 * static_cast<double>(n - 1))];
        s.avg_us = (s.total_ms * 1000.0) / static_cast<double>(n);
        return s;
        };

    auto print_header = [](const char* title) {
        std::cout << "\n================ " << title << " ================\n";
        std::cout << std::left
            << std::setw(14) << "Case/Step"
            << std::setw(12) << "Total(ms)"
            << std::setw(12) << "Avg(us)"
            << std::setw(12) << "Med(us)"
            << std::setw(12) << "P95(us)"
            << std::setw(12) << "Min(us)"
            << std::setw(12) << "Max(us)"
            << "\n" << std::string(86, '-') << "\n";
        };

    auto print_row = [](const std::string& label, const Stat& st) {
        std::cout << std::left << std::setw(14) << label
            << std::fixed << std::setprecision(2)
            << std::setw(12) << st.total_ms
            << std::setw(12) << st.avg_us
            << std::setw(12) << st.med_us
            << std::setw(12) << st.p95_us
            << std::setw(12) << st.min_us
            << std::setw(12) << st.max_us
            << "\n";
        };

    // =========================================================================
    // PHẦN 1: TEST KÍCH THƯỚC TỪ 1 BYTE -> 400 MB (emalloc / erealloc / efree)
    // =========================================================================
    const std::vector<QWORD> sizes = {
        1,
        16,
        64,
        256,
        1024,                   // 1 KB
        4096,                   // 4 KB
        65536,                  // 64 KB
        1048576,                // 1 MB
        16777216,               // 16 MB
        67108864,               // 64 MB
        209715200,              // 200 MB
        419430400               // 400 MB
    };

    print_header("PART 1: SIZE SWEEP (1B -> 400MB) - SINGLE THREAD");

    for (QWORD sz : sizes) {
        // 1.1 emalloc
        auto t0 = Clock::now();
        QWORD ptr = p->emalloc(sz);
        auto t1 = Clock::now();
        double m_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

        // 1.2 erealloc SHRINK (sz -> max(1, sz/2))
        QWORD shrink_sz = (sz > 1) ? (sz / 2) : 1;
        auto t2 = Clock::now();
        ptr = p->erealloc(ptr, shrink_sz);
        auto t3 = Clock::now();
        double r_shrink_us = std::chrono::duration<double, std::micro>(t3 - t2).count();

        // 1.3 erealloc EXPAND tại chỗ (tail) (shrink_sz -> sz)
        auto t4 = Clock::now();
        ptr = p->erealloc(ptr, sz);
        auto t5 = Clock::now();
        double r_expand_us = std::chrono::duration<double, std::micro>(t5 - t4).count();

        // 1.4 erealloc MOVE (chặn đuôi bằng 1 node nhỏ rồi expand gấp đôi)
        QWORD blocker = p->emalloc(32);
        QWORD move_sz = (sz <= 209715200) ? (sz * 2) : sz;
        auto t6 = Clock::now();
        ptr = p->erealloc(ptr, move_sz);
        auto t7 = Clock::now();
        double r_move_us = std::chrono::duration<double, std::micro>(t7 - t6).count();

        // 1.5 efree cả 2 node
        auto t8 = Clock::now();
        p->efree(blocker);
        p->efree(ptr);
        auto t9 = Clock::now();
        double f_us = std::chrono::duration<double, std::micro>(t9 - t8).count();

        std::cout << "Size=" << std::setw(10) << sz << "B"
            << " | emalloc=" << std::setw(9) << std::fixed << std::setprecision(2) << m_us << "us"
            << " | shrink=" << std::setw(9) << r_shrink_us << "us"
            << " | expand=" << std::setw(9) << r_expand_us << "us"
            << " | move=" << std::setw(9) << r_move_us << "us"
            << " | efree(2)=" << std::setw(9) << f_us << "us"
            << "\n";
    }

    // =========================================================================
    // PHẦN 2: BENCHMARK TUẦN TỰ THEO STEP 100 (4KB / 100 ALLOC)
    // =========================================================================
    print_header("PART 2: SEQUENTIAL STEP=100 (4KB/100 allocs) - emalloc");

    std::vector<QWORD> ptrs;
    ptrs.reserve(total_ops_step_test);

    std::mt19937_64 rng(20261219);
    std::uniform_int_distribution<QWORD> rand_sz(1, CHUNK_4KB_PER_100 * 2);

    std::vector<double> step_samples;
    step_samples.reserve(STEP);

    for (size_t i = 0; i < total_ops_step_test; ++i) {
        QWORD sz = (i % 2 == 0) ? CHUNK_4KB_PER_100 : rand_sz(rng); // xen kẽ cố định 40B và ngẫu nhiên
        auto t0 = Clock::now();
        QWORD q = p->emalloc(sz);
        auto t1 = Clock::now();

        ptrs.push_back(q);
        step_samples.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());

        if (step_samples.size() == STEP) {
            print_row(std::to_string(i + 1), calc_stat(step_samples));
            step_samples.clear();
        }
    }
    if (!step_samples.empty()) {
        print_row(std::to_string(total_ops_step_test), calc_stat(step_samples));
        step_samples.clear();
    }

    // =========================================================================
    // PHẦN 3: BENCHMARK erealloc THEO STEP 100 (SHRINK / EXPAND / MOVE)
    // =========================================================================
    print_header("PART 3: SEQUENTIAL STEP=100 - erealloc (shrink/expand/move)");

    for (size_t i = 0; i < ptrs.size(); ++i) {
        QWORD target_sz = 0;
        switch (i % 3) {
        case 0: target_sz = 16; break;   // shrink
        case 1: target_sz = 64; break;   // expand nhẹ
        case 2: target_sz = 256; break;  // force move
        }

        auto t0 = Clock::now();
        ptrs[i] = p->erealloc(ptrs[i], target_sz);
        auto t1 = Clock::now();

        step_samples.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());

        if (step_samples.size() == STEP) {
            print_row(std::to_string(i + 1), calc_stat(step_samples));
            step_samples.clear();
        }
    }
    if (!step_samples.empty()) {
        print_row(std::to_string(ptrs.size()), calc_stat(step_samples));
        step_samples.clear();
    }

    // =========================================================================
    // PHẦN 4: BENCHMARK efree THEO STEP 100
    // =========================================================================
    print_header("PART 4: SEQUENTIAL STEP=100 - efree");

    for (size_t i = 0; i < ptrs.size(); ++i) {
        auto t0 = Clock::now();
        p->efree(ptrs[i]);
        auto t1 = Clock::now();

        step_samples.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());

        if (step_samples.size() == STEP) {
            print_row(std::to_string(i + 1), calc_stat(step_samples));
            step_samples.clear();
        }
    }
    if (!step_samples.empty()) {
        print_row(std::to_string(ptrs.size()), calc_stat(step_samples));
        step_samples.clear();
    }

    std::cout << "================ BENCHMARK FINISHED ================\n";
}