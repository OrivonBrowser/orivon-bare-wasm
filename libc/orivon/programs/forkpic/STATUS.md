# Programs that fork and load libraries

Each recipe builds a program twice, unpatched, for Linux and for the host (the forkpic build), and holds the second to the first.
`bash libc/orivon/programs/forkpic/<name>.sh [fetch] [linux] [host] [test-linux] [test-host]`

| name | state | what a developer reads |
|---|---|---|
| bash `enable -f` | full | Its own loadable builtins load, run, run in subshells and unload, printing what Linux prints. |
| Lua C modules, `io.popen`, `os.execute` | full | Lua's suite, LuaSocket, LuaFileSystem and Lua CJSON answer as on Linux, but for one LuaSocket address check. |
| CPython extension modules as `.so`, `ctypes`, `subprocess(preexec_fn)` | different | Load and run as on Linux; a structure by value passed to a function that takes its members does not work, as in any wasm32. |
| `ctypes` callback with more than 1000 arguments | limit | The engine takes no function of more than 1000 parameters. |
| CPython `multiprocessing` with `fork` | different | Pools and shared values work; each forked process is a whole copy, so many of a large program pass 2 GB. |
| PHP shared extensions, `pcntl_fork` | full | Load from `extension=`; its tests of them answer as on Linux but where the fork build differs too. |
| Perl XS modules | different | All 52 XS modules build as `.so` files and load; POSIX, Socket, List::Util and DBI answer as on Linux but for a few checks. |
| nginx dynamic modules, several workers | different | Load and serve. Workers share datagrams differently, and no `ECONNREFUSED` reaches a UDP sender from outside. |
| Ruby `ext/*.so` | limit | `--spill-pointers` now works with libraries and `fork`; Ruby itself is not yet built that way. |
| numpy | limit | Its sources catch C++ exceptions, which a program with fork cannot. |

## Counts

| program | on this Linux | on the host |
|---|---|---|
| bash loadables script | same output | same output |
| Lua: suite, lfs, LuaSocket | pass | pass; `test_getaddrinfo.lua` asserts an address Linux answers differently |
| Lua CJSON tests | 95 of 104 | the same 95 |
| CPython, 24 test files | all pass | ctypes 475 ok 6 not; import 115/1; os 305/5; posix 144/1; signal 51/0; socket 496/9; mmap 40/3 |
| CPython `tests/python-mix.py` | | same output |
| PHP, 14 test folders | 965 pass, 1 fails | 936 pass, 25 fail |
| Perl tests with XS modules as `.so` | | first 115 files run (stopped there, not the whole list) |
| Perl DBI 1.646, 8 test files | | 689 ok, 2 not ok |
| nginx-tests, 111 files with checks | 93 pass, 1437 checks | 73 of the 93 pass, 1360 checks |

PHP's failures are `posix_errno`, ftp and redis stream wrappers over a local server, and socket options; the sources need
`-D__linux__` and `linux/filter.h`, which the toolchain lacks.
CPython fails `find_library` (no compiler on the host), file names that are not UTF-8, `test_makedev`, and three structures
passed by value to `atan2`. `test_subprocess` hangs in one test now and then.

What nginx-tests fails is the same in the build with `fork` alone, and much of it is the test's own doing: its symbolic
links are made on the computer's disk and followed there, its unix socket backends are programs of the computer, which a
page has none of, and it reloads by a signal from outside (`nginx -s reload` from a shell beside it reloads). With three
workers a balance that Linux keeps in one worker is spread over them.

## What the builds needed

| program | what |
|---|---|
| CPython | `sed` of the generated `Modules/Setup.stdlib` from `*static*` to `*shared*` (configure links every wasm32 module in); `__orivon_shared_always` |
| nginx | the check programs of configure run on the host (`../lang/wcc`); a static PCRE2 |
| PHP | `-D__linux__`, a copy of `linux/filter.h` |
| Perl | the checks of Configure run on the host (`../lang/wcc`); the Linux build's `miniperl` as host Perl; `-Ud_dirnamlen`, `-Dsysroot=/nowhere`, `-Dusrinc` of the sysroot; `make` run again after MakeMaker rewrites its Makefiles |
