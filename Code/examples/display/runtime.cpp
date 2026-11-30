// The freestanding build omits the standard startup library. ST's Reset_Handler
// calls this replacement after copying .data and clearing .bss, before main.
using Constructor = void (*)();

extern "C" {
// The linker script defines these bounds for the arrays of function pointers.
// C linkage lets the assembly startup and the linker use the names directly.
extern Constructor __preinit_array_start[], __preinit_array_end[];
extern Constructor __init_array_start[], __init_array_end[];

void __libc_init_array() {
    // Run early initialization hooks, then normal static initializers (such as
    // global C++ constructors). An empty array has identical start and end pointers.
    for (auto fn = __preinit_array_start; fn != __preinit_array_end; ++fn) (*fn)();
    for (auto fn = __init_array_start; fn != __init_array_end; ++fn) (*fn)();
}
}
