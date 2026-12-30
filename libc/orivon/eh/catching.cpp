// The C++ library's half of top/unwind.c in the builds eh and pic. In assembly, since a catch written in C++ would leave the exception on
// the runtime's list of those being handled: run(arg), and what is thrown out of it goes to __orivon_end_caught, which does not come back
// and is weak: a program with no threads has nothing that ends one. The throw is here too, and the tag weak, as the compiler defines it in
// every object that throws: else there would be two. A program with shared libraries is given the tag by the host.
__asm__(".globaltype __stack_pointer, i32\n"
        ".functype __orivon_end_caught (i32) -> ()\n"
        ".weak __orivon_end_caught\n"
#ifndef __PIC__
        ".weak __cpp_exception\n"
#endif
        ".tagtype __cpp_exception i32\n"
        ".section .text.__orivon_catching,\"\",@\n"
        ".globl __orivon_catching\n"
        ".type __orivon_catching,@function\n"
        "__orivon_catching:\n"
        ".functype __orivon_catching (i32, i32) -> (i32)\n"
        ".local i32\n"
        "global.get __stack_pointer\n"
        "local.set 2\n"
        "block i32\n"
        "try_table (catch __cpp_exception 0)\n"
        "local.get 1\n"
        "local.get 0\n"
        "call_indirect __indirect_function_table, (i32) -> (i32)\n"
        "return\n"
        "end_try_table\n"
        "unreachable\n"
        "end_block\n"
        "local.get 2\n"
        "global.set __stack_pointer\n"
        "call __orivon_end_caught\n"
        "unreachable\n"
        "end_function\n"
        ".section .text.__orivon_throw,\"\",@\n"
        ".globl __orivon_throw\n"
        ".type __orivon_throw,@function\n"
        "__orivon_throw:\n"
        ".functype __orivon_throw (i32) -> ()\n"
        "local.get 0\n"
        "throw __cpp_exception\n"
        "end_function\n");

// What a link of C++ asks for, so that these two are in it: the C library has them too, as functions that catch and throw nothing.
extern "C" { extern const char __orivon_catches; const char __orivon_catches = 1; }
