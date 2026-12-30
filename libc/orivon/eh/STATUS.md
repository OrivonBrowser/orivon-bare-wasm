# C++ exceptions with fork

| name | level | what a program sees |
|---|---|---|
| C++ exceptions in a program that forks | full | throw, catch by type and base, rethrow, nested and stored exceptions, cleanups, in threads and across C frames, as on Linux. |
| fork, vfork and setjmp inside a try, a catch or a destructor | full | Parent and child go on as on Linux; a child can rethrow what its parent was handling. |
| an exception nobody catches | different | SIGABRT and a message naming it, as on Linux, but destructors on the way out have run first. |
| pthread_exit and pthread_cancel | full | The destructors of the objects on the thread's stack run, `pthread_cleanup_push` handlers among them, as with glibc. A `catch (...)` on the way runs, and one that does not throw on is left all the same, where glibc ends the program. In `eh`, `pic` and `forkeh`; a C++ program built without exceptions ends its threads where they stand. |
| `_Unwind_ForcedUnwind` | different | Its function is asked once, at the end of the stack, not at each frame. |
| `_Unwind_Backtrace` | different | Finds no frame: a WebAssembly program cannot see its stack. |
| exceptions thrown from a signal handler | different | A `try` round `raise` catches it, where Linux ends the program; the signal then stays blocked. |
| time | different | A call inside a try costs about 8 ns more, a throw about as much as in the build without fork. |
| C++ with fork and shared libraries (`forkpic`) | full | Exceptions cross libraries that `dlopen` loads, in parent and child, as on Linux. |

## How it works

`scripts/wasixcc` takes this for a C++ program built with fork (`wasix++`, or a `.cpp` source or `-lc++`), unless it says `-fno-exceptions`:
the sysroot `sysroot-forkeh` and `-fexceptions -mllvm -enable-emscripten-cxx-exceptions`. A call inside a `try` is then an import
`invoke_<types>`, which the host answers with a WebAssembly function that catches the throw (`guest/exceptions.ts` in the host). The
throw itself is one WebAssembly instruction, which asyncify takes. `runtime.cpp` stands for libc++abi's personality and libunwind, and
`libc/cxx.sh` builds libc++ and libc++abi with `runtime.sh` (`libc/dev.sh forkeh`; `forkpiceh` for the build with shared libraries too). Every object of the program that catches is compiled this way: one
built with `-fwasm-exceptions` holds instructions asyncify refuses.

A thread's first function and `main` are called from `__orivon_catching` (`catching.cpp` in `eh` and `pic`, `catching-fork.cpp` here), and
`pthread_exit` throws to it (`top/unwind.c`). A program linked by `wasixcc` as C alone has neither, so a C++ library it opens with `dlopen` ends its
threads where they stand.

## Measured

One machine, Node 24, `-O2`; each figure is one of two runs.

| | eh | forkeh | native Linux |
|---|---|---|---|
| 1,000,000 throws caught one frame up | 270 ms | 360 ms | 780 ms |
| 10,000,000 calls inside `try` that do not throw | 18 ms | 80 to 110 ms | 6 ms |
| program of the benchmark | 237 KB | 381 KB | |
| program of `tests/throws.cpp` | 789 KB | 549 KB | |

## Real programs

| program | result |
|---|---|
| GoogleTest 1.15.2, its own tests (12 programs) | 11 pass as on Linux; death tests 63 of 64: `DoesNotExecuteAtforkHooks` expects `clone`, and here the handlers of `pthread_atfork` run. |
| Boost 1.88 Process v2, its own tests (`programs/lang-rust-cpp/boost.sh`) | 6 of 6. |
| Squid 6.12 (`--disable-shared --disable-loadable-modules`, `-include sys/stat.h`, no TLS or ESI) | builds; `squid -N` and `squid --foreground` (which forks its worker) fetch through it, answer a second request from the cache and write the error page. |
| CMake 3.31.3, unpatched (`-DCMAKE_USE_OPENSSL=OFF -DBUILD_CursesDialog=OFF`) | builds; `--version`, a `-P` script that starts itself and reads a bad JSON, and a configure of a project with no language behave as on Linux. |

Not tried: MariaDB's server.
