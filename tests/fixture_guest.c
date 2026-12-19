extern int ext_func(int x);

static int static_val = 42;
int* ptr_to_static = &static_val;
static int ctor_ext_result = 0;
static int ctor_hook_result = 0;

int guest_target_fn(int x) {
    return x * 3;
}

/* Indirect call through global pointer ensures GOT/data relocation is exercised. */
int (*target_fn_ptr)(int) = guest_target_fn;

__attribute__((constructor))
static void guest_ctor(void) {
    ctor_ext_result = ext_func(7);
    ctor_hook_result = target_fn_ptr(5);
}

int call_ext(int x) {
    return ext_func(x);
}

int read_ptr(void) {
    return *ptr_to_static;
}

int get_ctor_ext_result(void) {
    return ctor_ext_result;
}

int get_ctor_hook_result(void) {
    return ctor_hook_result;
}

int call_target_via_ptr(int x) {
    return target_fn_ptr(x);
}
