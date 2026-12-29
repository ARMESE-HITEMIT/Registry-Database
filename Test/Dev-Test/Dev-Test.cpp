#include <iostream>
#define private public
#define protected public
#include "../../Program Libraries/registry_editor/registry_editor-service-local.h"
#include "devtestlib.h"

void* c = nullptr; 

void a() {
	registry_editor_service_local::registry_database a;
	std::cout << registry_editor_service_local::registry_begin(a, "global.system_registry.regx.unsvprcss").error_code << "\n";

	//auto c = a.access_to(b, "*__root__*>abc");
	//std::cout << c.class_id << "\n" << c.error_code << "\n";
	//registry_editor_service_local::RVALUE asd;
	//c = b.get<registry_editor_service_local::RTYPE::RBYTE>(asd, "abc");
	//std::cout << c.class_id << "\n" << c.error_code << "\n";
	//std::cout << asd.read<registry_editor_service_local::RTYPE::RBYTE, QWORD>(c) << "\n";
	//std::cout << c.class_id << "\n" << c.error_code << "\n";

	// c = a.service->address->L1_cache;

	registry_editor_service_local::RITERATOR e;
	std::cout << a.access_to(e, "*__root__*>HKEY-CLASSES-ROOT>Policies>registry_editor>editor").error_code << "\n";

	QWORD c = 0;
	std::cout << e.get<registry_editor_service_local::RTYPE::RDWORD, QWORD>(c, "image_alpha_bits").error_code << "\n";
	registry_editor_service_local::RDIR f;
	e.list_dir(f);

	for (auto a : f) {
		std::cout << a.name << " | " << (QWORD)a.type << "\n";
	}
	std::string g;
	std::cout << e.get<registry_editor_service_local::RTYPE::RSTRING, std::string>(g, "recent_files").error_code << "\n";
	std::cout << g<< "\n";
	//auto p = a.service->address;
	//p->registers.malloc_root_address = 0x0000000000000030;
	//p->L1_max_sector = 1;
	//p->cache_handle = registry_editor_service_local::detail::filesystem::open_file((std::string(p->pointer_to_object->registry_file_path) + ".mmap").c_str());
	//registry_editor_service_local::detail::filesystem::fetch_chunk(a.service->address->cache_handle, a.service->address->L1_cache, registry_editor_service_local::detail::page_size, 0);

	// test zone
	{
		//benchmark_allocator_only(p);

		//p->efree(76);
		//auto sdt = p->emalloc(100);
		//std::cout << sdt << "\n";
		//p->efree(sdt);
		//sdt = p->emalloc(100);
		//std::cout << sdt << "\n";
		////std::cout << p->emalloc(100) << "\n";
		////p->efree(sdt);
		//std::cout << p->emalloc(100) << "\n";

	}
	registry_editor_service_local::detail::filesystem::flush_chunk(a.service->address->cache_handle, a.service->address->L1_cache, registry_editor_service_local::detail::page_size, a.service->address->L1_sector);
	registry_editor_service_local::detail::filesystem::flush_chunk(a.service->address->cache_handle, a.service->address->L1X_cache, registry_editor_service_local::detail::page_size, a.service->address->L1X_sector);

	// stop before this point cause this is a test. RAII pissed of everything
	//registry_editor_service_local::detail::filesystem::close_file(p->cache_handle);
}

int main() {
	a();
	//std::cout << static_cast<QWORD>((*(QWORD*)((BYTE*)c)));
	return 0;
}