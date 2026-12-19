#include <mcpelauncher/linker.h>

#include "../bionic/linker/linker.h"
#include "../bionic/linker/linker_soinfo.h"
#include "../bionic/linker/linker_debug.h"
#include <cstdlib>
#include <mutex>

void solist_init();
soinfo* soinfo_from_handle(void* handle);

namespace linker::libdl {
    std::unordered_map<std::string, void *> get_dl_symbols();
}

void linker::init() {
    std::lock_guard<std::recursive_mutex> lock(linker_get_dl_mutex());
    static bool initialized = false;
    if (initialized) {
        return;
    }
    initialized = true;

    const char* verbosity = getenv("MCPELAUNCHER_LINKER_VERBOSITY");
    if (verbosity && verbosity[0] != '\0') {
        char* end = nullptr;
        long val = strtol(verbosity, &end, 10);
        if (end != verbosity && *end == '\0') {
            g_ld_debug_verbosity = static_cast<int>(val);
        }
    }
    solist_init();
    linker::load_library("libdl.so", linker::libdl::get_dl_symbols());
}

void *linker::load_library(const char *name, const std::unordered_map<std::string, void *> &symbols) {
    std::lock_guard<std::recursive_mutex> lock(linker_get_dl_mutex());
    if (!name) {
        return nullptr;
    }
    auto lib = soinfo::load_library(name, symbols);
    if (!lib) {
        return nullptr;
    }
    lib->increment_ref_count();
    return lib->to_handle();
}

int linker::unload_library(void* handle) {
    std::lock_guard<std::recursive_mutex> lock(linker_get_dl_mutex());
    auto lib = soinfo_from_handle(handle);
    if (!lib || lib->get_ref_count() != 1) {
        return 1;
    }

    return dlclose(handle);
}

size_t linker::get_library_base(void *handle) {
    std::lock_guard<std::recursive_mutex> lock(linker_get_dl_mutex());
    auto s = soinfo_from_handle(handle);
    return s ? s->base : 0;
}

void linker::get_library_code_region(void *handle, size_t &base, size_t &size) {
    std::lock_guard<std::recursive_mutex> lock(linker_get_dl_mutex());
    base = 0;
    size = 0;
    auto s = soinfo_from_handle(handle);
    if (!s || !s->phdr) {
        return;
    }
    for (size_t i = 0; i < s->phnum; i++) {
        if (s->phdr[i].p_type == PT_LOAD && (s->phdr[i].p_flags & PF_X)) {
            base = s->load_bias + s->phdr[i].p_vaddr;
            size = s->phdr[i].p_memsz;
        }
    }
}

void linker::relocate(void *handle, const std::unordered_map<std::string, void *> &symbols) {
    std::lock_guard<std::recursive_mutex> lock(linker_get_dl_mutex());
    auto soinfo = soinfo_from_handle(handle);
    if (!soinfo) {
        return;
    }
    soinfo->add_symbols(symbols);
}

extern "C" void android_set_abort_message(const char* /*msg*/) {
}

extern "C" void __loader_assert(const char* file, int line, const char* msg) {
    fprintf(stderr, "linker assert failed at %s:%i: %s\n", file, line, msg);
    abort();
}

extern int do_dlclose(void* handle);

int linker::dlclose_unlocked(void* handle) {
    return do_dlclose(handle);
}