# fork, threads and memory

| name | state | what a program sees |
|---|---|---|
| a link with `WASIXCC_RUN_WASM_OPT=no` | full | The program is rewritten all the same, as fork and `setjmp` need; a configure script's probe is left alone, and `ORIVON_NO_ASYNCIFY=1` leaves it to a build that does it itself. |
| fork in a program with threads | full | malloc, mmap, streams, locales, time, dlopen and the library's other calls work in the child, whatever the other threads were doing. |
| pthread_once in a fork's child | full | An initialiser another thread was in runs again in the child, as on Linux. |
| a stream another thread had locked, in a fork's child | full | Free, as on Linux; one the forking thread had locked stays its own. |
| mmap, munmap and a pending pthread_cancel | full | Neither is a cancellation point; msync is one. |
| a detached thread's end | full | Writes nothing into its stack once another thread may have it. |
| fork and vfork in a vfork child | full | A fork there copies the memory with the child's own number, signals, folder and descriptors; vforks nest, at most 8 deep in the builds with exceptions (then EAGAIN). |
| a vfork child killed while one of its own runs | different | That one is ended too: Linux lets it go on. |
| vfork beside other threads | different | A handler, disposition or folder another thread sets stays. Relative paths of other threads follow the child's chdir until it execs. |
| longjmp and fork from a handler on an alternate stack | full | In the first thread and in others. |
| siglongjmp out of a computing loop inside makecontext | full | With the loop checks on, as in a terminal. |
| a killed child that only computes, in shared memory | different | It may write for two more seconds in a browser; its pages are not handed out again and its robust mutexes not given up meanwhile. |

## The library's locks, and what a fork's child finds

`fork.c` handles each; vfork takes none. `tests/locks-held.c`, `locks-held-more.c`, `once-held.c`, `first-threads.cpp` and `static-held.cpp` prove them.

| Lock | In the child |
|---|---|
| dlmalloc's heap and parameter locks | taken before the copy; made new |
| mman, sbrk, sigaction's table, pthread keys, the `__atomic_*` locks, modules (dlopen), getprotobyname_r | taken before the copy; made new |
| atexit, at_quick_exit, dlerror, gettext, locale, random, sem_open, stream list, syslog, time zone, bump allocator, working folder, preopens, fmtmsg, environment | taken before the copy; made new |
| ptc (thread creation), thread list | taken before the copy; released |
| pthread_atfork's list | held across the handlers, then released |
| abort | taken in `_Fork`; released |
| each stream's own lock | freed, or renamed to the child's thread |
| each thread's killlock | the forking thread's is made new; the others' threads are gone |
| pthread_once words | told apart by the number of forks the memory came through |
| DIR streams (`readdir_r`, `seekdir`), `getaddrinfo` results, AIO's map | DIR and results: not handled, as glibc does not; AIO: `aio.c`'s own handler |
| std::call_once and C++'s static objects of a function | told apart as pthread_once words are, and run again in the child: Linux does the first, and its child waits for ever for the second |
| the program's own mutexes, semaphores | the program's, as on Linux |
