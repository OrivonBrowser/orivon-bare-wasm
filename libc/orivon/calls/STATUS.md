# calls

A function called through a pointer of another type. Native code allows it; WebAssembly checks the type at every indirect call and traps.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| Signal handlers of another type (`void f()`, `int f(int)`, one argument for three or the other way) | full | They run, also on the alternate stack. |
| Callbacks of `qsort`, `bsearch`, `lsearch`, the `tsearch` family, `scandir`, `ftw`, `nftw`, `glob` | full | A function declared with fewer or more arguments, or another integer result, is called as on Linux. |
| `atexit`, `at_quick_exit`, `pthread_atfork`, `pthread_once`, key destructors, cleanup handlers, thread functions | full | They run whatever their declared arguments and integer result. |
| `SIGEV_THREAD` notify functions, `makecontext`, `dl_iterate_phdr`, `fopencookie`, `clone` | full | They run whatever their declared arguments and integer result. |
| A program's own calls through a pointer of another type | full | They run as on Linux, in the program and its libraries, with nothing to set. |
| A callback that takes a float where an integer is given, or the reverse | different | It is given the bits, another number, as on a 32-bit Linux, and a line says so once. A 64-bit Linux passes what another register holds. |
| A call that gives a variadic function, or takes it for one, another number of arguments | different | Arguments are matched by position, so a variadic function reads wrong ones; a line says so once per pair of types. |
| A mistyped call inside `try`, or past destructors, in C++ built with fork | limit | It traps: those calls go through the exception catcher, which calls the exact type. |
| Very many function types: the call's type has more than 24 that could be meant | limit | A function outside the 24 nearest types still traps. |
| A tail call through a pointer of another type | limit | It traps: only clang's `-mtail-call` writes one. |
| vmsplice into a pipe | full | It takes what the pipe has room for and says how much; with SPLICE_F_NONBLOCK a full pipe is EAGAIN. |
| An argument that is none to sync_file_range, readahead, tee, splice, wait4, settimeofday, mq_notify, timer_gettime, prctl | full | The errno Linux answers an ordinary user. |

To find the calls in a program: clang's `-Wcast-function-type-strict` names every cast to another function type, and
`-Wincompatible-function-pointer-types` (on by default) every assignment without a cast.

The host rewrites a program and its libraries as it loads them: a missing argument is 0, an extra one is dropped, a
missing result is 0 and a number of another size is cut, or widened without sign (`../declared/README.md`). Each table slot's type is remembered in a small array, so a call of the
right type costs a compare more. `ORIVON_CALL_CASTS=0` in the first program's environment leaves the whole family as it
was compiled, where such a call traps. binaryen's `--fpcast-emu` is not the way: it changes every table function's type,
which `reflect_signature`, `call_dynamic` and the thread and signal entries read.

Cost, in Node 24, on against off:

| What | Cost |
|---|---|
| A loop of calls that only add one | under 0.5 ns more a call |
| CPython 3.13, five pyperformance programs | 1 to 9 % (machine noise is about 5 %) |
| CPython `-c pass`, to start | 0.2 s more in 2.4 s |
| Module size: CPython, SQLite, Lua | +0.6 %, +9 %, +12 % |

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| `sched_getattr`, `sched_setattr` | different | Policy and niceness are kept and read back; nothing is scheduled by them, and realtime and deadline are refused (`EPERM`). |
| A `/proc/<pid>` folder as a pidfd | full | `pidfd_send_signal` takes it, and answers `ESRCH` once the process is gone. |
| Calls on an `O_PATH` descriptor | full | `ioctl`, `mmap` and the socket calls answer `EBADF`. |
| `RNDGETENTCNT` on `/dev/random` and `/dev/urandom` | full | It answers 256, as a current Linux does. |
| Timed waits (`poll`, `select`, `epoll_wait`, `nanosleep`) | different | They end about 0.1 to 0.5 ms later than on Linux. |
| 64 programs, 1,024 descriptors each | limit | `fork` past 64 programs answers `EAGAIN`, and `pipe` past 1,024 descriptors `EMFILE`. |
