#include <mcpelauncher/linker.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#define REQUIRE(cond)                                                            \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            abort();                                                             \
        }                                                                        \
    } while (0)

static int orig_ext(int x) { return x + 10; }
static int reloc_ext(int x) { return x + 200; }

static mcpelauncher_hook_t* g_active_hook = nullptr;
static int g_hook_saw_orig_nonnull = 0;

static int hooked_guest_target(int x) {
    if (g_active_hook != nullptr && g_active_hook->value != nullptr) {
        g_hook_saw_orig_nonnull = 1;
        auto orig_fn = reinterpret_cast<int(*)(int)>(g_active_hook->value);
        return orig_fn(x) + 1;
    }
    return -999;
}

static void test_init_and_boundaries() {
    // Non-numeric verbosity env must not throw/abort.
    setenv("MCPELAUNCHER_LINKER_VERBOSITY", "not_a_number", 1);
    linker::init();
    // Second init must be an idempotent no-op.
    linker::init();

    // POSIX dlopen(nullptr, ...) must return a valid handle, not segfault.
    void* self_handle = linker::dlopen(nullptr, RTLD_LAZY);
    REQUIRE(self_handle != nullptr);

    // Null-handle boundary safety.
    REQUIRE(linker::get_library_base(nullptr) == 0);
    size_t base = 0xdeadbeef, size = 0xdeadbeef;
    linker::get_library_code_region(nullptr, base, size);
    REQUIRE(base == 0 && size == 0);
    linker::relocate(nullptr, {});
    REQUIRE(linker::unload_library(nullptr) == 1);
    REQUIRE(linker::load_library(nullptr, {}) == nullptr);

    printf("[PASS] init, idempotency, dlopen(nullptr), null-handle boundaries\n");
}

static void test_virtual_library_lifetime() {
    void* h = nullptr;
    {
        // Ephemeral heap string (> SSO) to verify soname_ does not dangle.
        std::string ephemeral_name = "libephemeral_virtual_shim_1234567890_heap.so";
        h = linker::load_library(ephemeral_name.c_str(), {{"virt_sym", reinterpret_cast<void*>(0x1234)}});
        REQUIRE(h != nullptr);
        ephemeral_name.assign(ephemeral_name.size(), 'X');
    }
    std::string clobber(48, 'Z');
    (void)clobber;

    void* found = linker::dlopen("libephemeral_virtual_shim_1234567890_heap.so", RTLD_NOLOAD);
    REQUIRE(found == h);
    REQUIRE(linker::dlsym(h, "virt_sym") == reinterpret_cast<void*>(0x1234));

    // dlclose drops refcount from 2 to 1; library remains loaded.
    REQUIRE(linker::dlclose(found) == 0);
    REQUIRE(linker::dlsym(h, "virt_sym") == reinterpret_cast<void*>(0x1234));

    // unload_library drops final refcount from 1 to 0.
    REQUIRE(linker::unload_library(h) == 0);
    REQUIRE(linker::dlopen("libephemeral_virtual_shim_1234567890_heap.so", RTLD_NOLOAD) == nullptr);

    printf("[PASS] virtual library lifetime and non-dangling soname\n");
}

static void test_elf_load_relocate_and_unload(const char* path, const char* label) {
    void* host_h = linker::load_library("libmcpe_test_host.so", {{"ext_func", reinterpret_cast<void*>(orig_ext)}});
    REQUIRE(host_h != nullptr);

    void* h = linker::dlopen(path, RTLD_NOW);
    if (!h) {
        fprintf(stderr, "dlopen(%s) failed: %s\n", path, linker::dlerror());
    }
    REQUIRE(h != nullptr);

    auto read_ptr = reinterpret_cast<int(*)()>(linker::dlsym(h, "read_ptr"));
    auto call_ext = reinterpret_cast<int(*)(int)>(linker::dlsym(h, "call_ext"));
    auto get_ctor_ext = reinterpret_cast<int(*)()>(linker::dlsym(h, "get_ctor_ext_result"));
    REQUIRE(read_ptr && call_ext && get_ctor_ext);

    REQUIRE(read_ptr() == 42);
    REQUIRE(call_ext(5) == 15);
    REQUIRE(get_ctor_ext() == 17);

    // Code region must be populated and non-zero.
    size_t code_base = 0, code_size = 0;
    linker::get_library_code_region(h, code_base, code_size);
    REQUIRE(code_base != 0 && code_size > 0);
    REQUIRE(linker::get_library_base(h) != 0);

    // dladdr must resolve symbol inside loaded library.
    Dl_info info = {};
    REQUIRE(linker::dladdr(reinterpret_cast<void*>(read_ptr), &info) != 0);
    REQUIRE(info.dli_fbase != nullptr);
    REQUIRE(info.dli_sname != nullptr && strcmp(info.dli_sname, "read_ptr") == 0);

    // Post-link relocate() must update external symbol without corrupting relative/RELR pointers
    // and must work cleanly with RELRO protection enabled.
    linker::relocate(h, {{"ext_func", reinterpret_cast<void*>(reloc_ext)}});
    REQUIRE(call_ext(5) == 205);
    REQUIRE(read_ptr() == 42);

    // Unload and reload cycle verifies _r_debug head removal and clean munmap.
    REQUIRE(linker::dlclose(h) == 0);
    REQUIRE(linker::dlopen(path, RTLD_NOLOAD) == nullptr);

    void* h2 = linker::dlopen(path, RTLD_NOW);
    REQUIRE(h2 != nullptr);
    auto read_ptr2 = reinterpret_cast<int(*)()>(linker::dlsym(h2, "read_ptr"));
    REQUIRE(read_ptr2 && read_ptr2() == 42);
    REQUIRE(linker::dlclose(h2) == 0);

    REQUIRE(linker::unload_library(host_h) == 0);
    printf("[PASS] ELF load, RELRO-safe relocate, dladdr, and reload (%s)\n", label);
}

static void test_mcpelauncher_hooks(const char* path) {
    void* host_h = linker::load_library("libmcpe_test_host.so", {{"ext_func", reinterpret_cast<void*>(orig_ext)}});
    REQUIRE(host_h != nullptr);

    g_hook_saw_orig_nonnull = 0;

    mcpelauncher_hook_t hooks[] = {
        {"guest_target_fn", reinterpret_cast<void*>(hooked_guest_target)},
        {nullptr, nullptr},
    };
    g_active_hook = &hooks[0];
    android_dlextinfo ext = {};
    ext.flags = ANDROID_DLEXT_MCPELAUNCHER_HOOKS;
    ext.mcpelauncher_hooks = hooks;

    void* h = linker::dlopen_ext(path, RTLD_NOW, &ext);
    if (!h) {
        fprintf(stderr, "dlopen_ext(%s) failed: %s\n", path, linker::dlerror());
    }
    REQUIRE(h != nullptr);

    // Hook orig must have been populated BEFORE constructor ran.
    REQUIRE(hooks[0].value != nullptr);
    REQUIRE(g_hook_saw_orig_nonnull == 1);

    auto get_ctor_hook = reinterpret_cast<int(*)()>(linker::dlsym(h, "get_ctor_hook_result"));
    REQUIRE(get_ctor_hook != nullptr);
    REQUIRE(get_ctor_hook() == 16);

    auto call_target = reinterpret_cast<int(*)(int)>(linker::dlsym(h, "call_target_via_ptr"));
    REQUIRE(call_target != nullptr);
    REQUIRE(call_target(5) == 16);

    // Overwrite stack hooks array and perform another lookup to verify orig pointer was cleared.
    g_active_hook = nullptr;
    void* sentinel = reinterpret_cast<void*>(0xdeadbeef);
    hooks[0].value = sentinel;
    void* sym = linker::dlsym(h, "guest_target_fn");
    REQUIRE(sym == reinterpret_cast<void*>(hooked_guest_target));
    REQUIRE(hooks[0].value == sentinel);

    REQUIRE(linker::dlclose(h) == 0);
    REQUIRE(linker::unload_library(host_h) == 0);
    printf("[PASS] ANDROID_DLEXT_MCPELAUNCHER_HOOKS orig resolution and lifetime\n");
}

static void test_multithreaded_lookups_and_benchmark() {
    std::vector<void*> handles;
    for (int i = 0; i < 20; ++i) {
        std::string name = "libbench_virt_" + std::to_string(i) + ".so";
        std::unordered_map<std::string, void*> syms;
        for (int j = 0; j < 200; ++j) {
            syms["_ZN9minecraft6symbol_" + std::to_string(i) + "_" + std::to_string(j) + "_long_mangled_nameEv"] =
                reinterpret_cast<void*>(static_cast<uintptr_t>(0x1000 + j));
        }
        void* h = linker::load_library(name.c_str(), syms);
        REQUIRE(h != nullptr);
        handles.push_back(h);
    }

    const char* target = "_ZN9minecraft6symbol_19_199_long_mangled_nameEv";
    auto t0 = std::chrono::steady_clock::now();
    void* p = nullptr;
    for (int k = 0; k < 50000; ++k) {
        p = linker::dlsym(RTLD_DEFAULT, target);
    }
    auto t1 = std::chrono::steady_clock::now();
    REQUIRE(p == reinterpret_cast<void*>(static_cast<uintptr_t>(0x1000 + 199)));
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    printf("[BENCH] 50k RTLD_DEFAULT dlsym across 20 virtual libs: %.2f ms\n", ms);

    // Concurrent lookups + base queries across 4 threads.
    std::atomic<bool> ok{true};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&]() {
            for (int k = 0; k < 2000; ++k) {
                void* r = linker::dlsym(RTLD_DEFAULT, target);
                if (r != reinterpret_cast<void*>(static_cast<uintptr_t>(0x1000 + 199))) {
                    ok.store(false);
                }
                linker::get_library_base(handles[k % handles.size()]);
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    REQUIRE(ok.load());

    for (void* h : handles) {
        REQUIRE(linker::unload_library(h) == 0);
    }
    printf("[PASS] concurrent lookups and virtual library cleanup\n");
}

int main() {
    test_init_and_boundaries();
    test_virtual_library_lifetime();
    test_elf_load_relocate_and_unload(FIXTURE_PLAIN_PATH, "plain");
#ifdef FIXTURE_RELR_PATH
    test_elf_load_relocate_and_unload(FIXTURE_RELR_PATH, "DT_RELR");
#endif
    test_mcpelauncher_hooks(FIXTURE_PLAIN_PATH);
    test_multithreaded_lookups_and_benchmark();
    return 0;
}
