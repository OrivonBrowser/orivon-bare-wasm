# What a program is told before its first include

`scripts/wasixcc` (installed by `scripts/toolchain.sh` for `wasixcc` and `wasix++`) defines the names; `cxx.sh` mends the toolchain's C++ library to agree.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| `__linux__`, `__linux`, `__unix__`, `__unix` | full | Defined before the first include in every build, C and C++, as on Linux; `-U__linux__` takes it back. |
| `linux`, `unix` | full | Defined to 1 in GNU dialects (the default), not with `-std=c99` or `-ansi`, as gcc does. |
| `__gnu_linux__` | full | Not defined: it means glibc, and gcc leaves it undefined on a musl Linux too. |
| `__wasi__` | different | Not defined, since programs switch off signals, processes, sockets and record locks for it. `ORIVON_WASI=1` or `-D__wasi__` brings it back. |
| `__wasm__`, `__wasm32__`, `__orivon__` | full | Defined: code that depends on the processor asks the first two, and `__orivon__` names this system. |
| `__wasix__` | full | As the WASIX headers define it, for a program that includes them. |
| inode numbers (`st_ino`) | different | A file made again has a new number, and renaming keeps it; after the next visit a renamed file answers its new name's number. |
| Code that takes `__linux__` to mean x86 or ARM | different | Assembly, raw system call numbers and `/proc` layouts of one processor do not apply: numbers are the asm-generic ones. |
| C++ `std::atomic::wait`, `latch`, `semaphore`, `barrier` | full | Link and wait as on Linux. |
| `std::filesystem` directory iteration and `remove_all` | full | Lists entries with their types as on Linux. |
| `linux/mman.h` | full | The names of `sys/mman.h` and `MLOCK_ONFAULT`, for programs that include it. |
| `linux/aio_abi.h` | different | The layouts only: `io_setup` says `ENOSYS`, as a Linux built without it does. |
| GoogleTest death tests in a build with exceptions | limit | They call `fork`: use the build with fork, or set `GTEST_HAS_FILE_SYSTEM=0`. |
| gnulib programs that handle stack overflow (grep, diffutils) | different | Cross-configured, they need `sv_cv_stack_direction=-1`: gnulib knows no direction for wasm32. |

## Why `__wasi__` is taken back

In the sources of 48 widely used C and C++ projects, 8 ask `__wasi__` in their own code (CPython, mimalloc, LLVM's support
library, Ruby, OpenSSL, abseil, doctest, SQLite), and each use switches off something this system has: threads, signals,
`mmap`, record locks and WAL, processes, syslog, process times. `__wasm__` covers what depends on the processor. For the
build system, `wasm32-unknown-linux-musl`, CMake `Linux` and Meson `linux` take the Linux path: of ten `configure` scripts
given three targets, `wasm32-wasi` lost `HAVE_MMAP` and made gnulib assume bugs, and `linux-gnu` assumed glibc.

## Run with it

| program | what was run | result |
|---|---|---|
| SQLite 3.50.4 | all `lock*` and `wal*` tests of `testfixture`, no flag of ours | 0 errors, as on Linux |
| CPython 3.13, forkpic | `test_ctypes`, `test_sqlite3`, and the recipe's list | ctypes 192 of 194 (the 2 need gcc or ld to find a library), sqlite3 507 of 507 |
| OpenSSL 3.5.2, `no-dso` | `sslapitest`, `evp_extra_test`, `threadstest`, `drbgtest`, `rand_test`, BIO tests | all pass |
| GLib 2.85, `ORIVON_CALL_CASTS=1` | 25 of its `glib` and `gio` test programs | all but the tests below |
| libuv 1.51.0 | its tests | 411 of 420 |
| spdlog 1.15.3 (threads, `std::filesystem`) | its tests, one at a time | 167 of 167 |

GLib's tests that differ: `socket/ipv6_v4mapped`, `pollable/unix/nulldev` (`epoll` takes `/dev/null`), two `scope-id` tests
(`%lo`), two `file/replace` tests (`mknod` of a socket answers `EPERM`), `exit-status/trapped` (`ptrace`), `date/strftime` and
`month_substring` (musl), `mkdir-with-parents` (`/usr` answers `ENOENT`, not `EACCES`), and
`mainloop/simultaneous-source-context-destruction`, which starts 12,000 threads and passes its time limit.

CPython's own recursion limit counts more frames than the engine's stack holds, with or without `__wasi__`: a `repr` of a
list nested 4,900 deep ends with `SIGSEGV`, not `RecursionError`.
