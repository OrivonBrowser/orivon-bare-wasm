# Language runtimes, by their own suites

CPython 3.13.18, Lua 5.4.8 and Tcl 8.6.17, unpatched, built with the recipes here and run on the host in plain Node
(`python.sh test-host`, `lua.sh test-host`, `tcl.sh test-host`). The C tests in `tests/` hold what these runs found.

## CPython, the whole suite (23 December)

Every test file CPython lists (`python.sh test-linux all`, `test-host all`), each in a process of its own, one log each.
Linux is this computer's, built from the same source. Three builds are made with our library:

| build | what it is | what it is for |
|---|---|---|
| `wasm` | fork, linked statically | the whole suite's first run |
| `forkpic` | fork and `dlopen`, C extensions | the closest to Linux's: `ctypes` callbacks, `pythonapi`, loaded modules |
| `shared` | exceptions and `dlopen`, C and C++ extensions, no fork | numpy and other C++ extensions |

The whole suite ran on `wasm`: 481 files, 38271 tests passed, 42666 on Linux for the same files. The files with a
difference were run again on `forkpic`, which passes them as far as this table says:

The newest run of each, after the host was last joined:

| file | `forkpic`, ok / not ok | Linux | why the rest differ |
|---|---|---|---|
| os | 310 / 0 | 310 / 0 | nothing |
| subprocess | 311 / 0 | 312 / 0 | |
| pathlib, unittest, threading, import, tempfile | 1001, 1075, 209, 116, 114 / 0 | the same | nothing |
| asyncio subprocess and server, types, importlib | 161, 12, 124, 1320 / 0 | the same | nothing |
| multiprocessing (spawn, fork, forkserver), concurrent.futures | every file passes but `Pool(200)` | all pass | at most 64 programs at once |
| socket | 502 / 2 | 463 / 0 | a name that is not UTF-8; `AF_INET` is 1, not 2 |
| ctypes | 475 / 6 | 493 / 0 | no `gcc` or `ld` to search with; a structure of two doubles passed as two arguments (x86's convention); a callback of 1024 arguments |
| capi, bytes, code, compileall, pkgutil, pyclbr | 938, 313, 35, 139, 28, 6 / 0 | the same | nothing |
| datetime | 976 / 1 | | a type check across sub-interpreters |
| posix, shutil, signal, time, mmap | 145/1, 158/1, 51/1, 61/1, 41/2 | 145, 157, 52, 61, 45 | musl's `NODEV`; no disk size where the host has none; `pidfd_send_signal` takes no `/proc` folder; `thread_time`, left out by CPython in a build that defines `__wasi__`, as the one measured did; a file of several gigabytes |

The `wasm` build, run again on the newest host and library: os 309 / 1, subprocess 311 / 0, socket 502 / 2,
compile 173 / 0, fileio 98 / 0.

Why others differ on every build:
- Very deep recursion (`test_compile`, `test_exceptions`, `test_frame` `repr_deep`; each file stops there) crashes the `forkpic` build where
  Linux raises `RecursionError`: the engine's call stack is smaller than 8 MB of Linux's stack. The `wasm` build passes it.
- musl, not the host: C locale coercion, collation, `strptime` in other locales, `fma`'s sign of zero.
- Faults that are signals on Linux (`faulthandler`), urgent data (`ftplib` abort), a write to `/dev/tty` with no terminal
  (goes to the output), names that are not UTF-8 (`cmd_line_script`, `ntpath`, `posixpath`, `unicode_file`).
- At most 64 programs at once: `multiprocessing`'s `Pool(200)` raises `BlockingIOError`, as Linux does at its own limit.

Not built, so not run on these: `_dbm`, `_gdbm`, `tkinter`, `uuid`; `forkpic` and `shared` are built with zlib only
(ssl, sqlite, lzma, bz2, curses and readline are in `wasm`, where their files pass: ssl 186, sqlite3 507, lzma 120).

## Packages from PyPI, on the `shared` build (`python-wheel.sh`)

Built from each package's source distribution, unpatched, installed as wheels.

| package | its own tests on the host |
|---|---|
| numpy 2.5.5: `linalg`, `fft`, `polynomial` | 1241 passed, 0 failed |
| numpy: `random`, `lib`, `ma` | 10502 passed, 0 failed |
| numpy: `_core` (needs `ORIVON_CALL_CASTS=1`) | 35644 passed, 6 failed: floating-point exception flags (3), no CPU features to disable (3) |
| markupsafe 3.0.4, msgpack 1.2.4 | 239 passed, 0 failed |
| regex 2026.12.19 (needs `ORIVON_CALL_CASTS=1`) | 344 passed, 0 failed |

`pip install` from PyPI works on the `wasm` build over the program's sockets (tried with `requests`, then used).

What a developer meets:
- A build that loads C++ extensions has no `fork`, so no `subprocess` module: pytest and other programs that import it
  need the `forkpic` build, which loads C only.
- A C program that loads C++ libraries links the C++ library into itself (`python.sh shared` does).
- Some C extensions call a function through a pointer of another type, which Linux allows and WebAssembly does not; the
  host runs those with `ORIVON_CALL_CASTS=1`, and says so when a program dies of it.

## Lua

The suite ends `final OK` (the recipe drops the checks that need glibc's locale names, Ctrl-C of a script that only
computes, and the newer shell's exec of the last command).

## Tcl

All 152 test files, each in an interpreter of its own: 43728 passed, 12 failed, 3413 skipped of 47153; Linux here:
43627 passed, 5 failed of 47084. The failures: 5 of `cmdAH` fail on Linux here too and `cmdAH-25.3` finds `/` owned by
the user; ports under 1024 may be bound (`socket` 5.1, 5.3); `LANG=C` is `ascii`, as with musl on Linux (`unixInit` 3.1,
3.2); `interp-36.7` gives a background error 10 ms to be handled, which a loaded machine does not do.

## The table

| name | state | what a developer reads |
|---|---|---|
| `vfork` in a program with threads | full | The child runs no `pthread_atfork` handler and leaves the parent's locks and threads alone. |
| A server on `0.0.0.0` and an IPv6-only `::` | full | Both bind one port; `IPV6_V6ONLY` is honoured. |
| IPv6 zone by interface name (`%lo`) | full | `getaddrinfo` and `getnameinfo` read and write it. |
| Listening on a port under 1024 | different | Allowed, where Linux refuses an ordinary user with EACCES. |
| Preopened folders | different | Open as descriptors 3 and up in every program. |
| Inode number of a file made again under one name | full | Another number while the old file is open or its socket bound, as on Linux. |
| File names that are not UTF-8 | limit | EINVAL. |
| Processes in one family | limit | 64; one more is EAGAIN. |
| libffi closures in a build with `fork` | limit | Only in a program linked for `dlopen`; CPython's `forkpic` build has them. |
| CPython with fork | full | Builds unpatched; its suite passes but for the differences above. |
| CPython C extensions | full | Built as wheels and loaded with `dlopen`, in the build with fork too. |
| CPython C++ extensions | limit | Only in a build without fork, so without `subprocess`. |
| Very deep recursion | limit | A build with fork and loaded libraries can crash where Linux raises `RecursionError`. |
