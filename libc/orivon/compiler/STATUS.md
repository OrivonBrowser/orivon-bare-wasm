# What the compiler does to a program

| What | level | what a program sees |
|---|---|---|
| `p[-sizeof(x)]`, a negative constant of an unsigned type as an index | full | The word before `p`, as on Linux (`scripts/clang`). |
| `-Og` | full | The program starts and is right; a debugger may miss a variable that is no longer used. |
| A handler that interrupts a computing function | full | The function's own variables are left alone. |
| Functions and variables of a program under names of the library's | full | The library calls its own (`libc/private-names.mjs`). |
| `setjmp` in a C++ function whose scopes hold objects | full | A jump back leaves them alone, each is destroyed once. |
| `longjmp` over functions whose scopes hold objects | different | In the builds with exceptions their objects are destroyed, as MSVC does; C++ leaves it undefined, gcc on Linux destroys none. |
| `long double` with 113 bits, `long` with 4 bytes, conversions out of range, `__builtin_trap`, sanitizers | different | `kit/GUIDE.md`, "What the compiler does differently". |

`tests/` says each of it. Beside them, clean when this was written, on the host in Node: gcc's C torture tests (the 1,512 that build, in eh, fork and pic), LLVM's `UnitTests`,
`Regression` and `Benchmarks` in C, and 510 programs of Csmith in every build at `-O0` to `-O3` and `-Os`.
