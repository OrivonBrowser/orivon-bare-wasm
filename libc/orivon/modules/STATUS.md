| name | state | what a program sees |
|---|---|---|
| dladdr, dladdr1 | full | File and base always; symbol names for what a module exports, so none in a statically linked program, as Linux without -rdynamic. |
| dl_iterate_phdr, link.h | full | One entry a module; its segments hold every address of its data and functions. |
| dladdr, dl_iterate_phdr, RTLD_NEXT on an older host | different | A host without them finds no module and no next symbol; the program runs on. |
| dlinfo | full | RTLD_DI_LINKMAP, RTLD_DI_ORIGIN and RTLD_DI_LMID answer. |
| RTLD_NEXT | full | Looks in what comes after the caller where its own names are looked for, then in the program, where the C library is. |
| Two definitions of one name | full | The first one wins for every module, as on Linux; a library linked with -Bsymbolic keeps its own. clang puts a library's own exported functions in line where it can, unless it is given -fsemantic-interposition. |
| RTLD_DEEPBIND, RTLD_NOW with a missing function, RTLD_LAZY | full | As on Linux. |
| dlvsym | different | Looks the name up; libraries have no symbol versions. |
| dlclose | full | The last one runs the library's destructors and lets go of it: its memory is used again, and the next dlopen begins afresh. |
| setjmp, longjmp, sigsetjmp, siglongjmp | full | In every build, with the signal mask saved and restored as asked. |
| gnu/lib-names.h | full | LIBC_SO, LIBM_SO and the others, each answered by the program itself. |
| LD_PRELOAD | limit | Preloaded libraries load first and their functions replace those libraries and the C library give; calls inside the program to its own functions stay. |
| dlopen of libc.so.6 and the others | full | Opens the program itself, where the C library is. |
| $ORIGIN, run path, LD_LIBRARY_PATH | full | Followed for needed libraries and for dlopen, using the program's run path. |
| mmap: MAP_FIXED, MAP_FIXED_NOREPLACE, hints | full | Placed where asked when the place is free or a mapping; MAP_FIXED over the program's heap is ENOMEM. |
| mmap: PROT_NONE, MAP_NORESERVE | different | A reservation takes real address space, so a very large one answers ENOMEM; allocators then ask for less. |
| mmap, mprotect: read-only, none, exec | limit | Accepted and not enforced: a write does not fault. Memory cannot be run; asking for write and exec prints one line at a terminal. |
| mmap: MAP_SHARED_VALIDATE, MAP_32BIT, MAP_GROWSDOWN, MAP_HUGETLB | full | As Linux answers; MAP_GROWSDOWN maps what was asked and grows nothing; huge pages are ENOMEM. |
| mremap | full | Grows in place or moves, shrinks, MREMAP_FIXED; MREMAP_DONTUNMAP is EINVAL. |
| munmap of part of a mapping | full | The rest stays; the pages are used again, though the memory never shrinks. |
| madvise | different | DONTNEED zeroes anonymous pages, WIPEONFORK wipes in the child; a private file mapping keeps its changes. |
| posix_madvise, mincore | full | Advice is checked; every mapped page reports as in memory. |
| mlock, mlock2, mlockall, munlock, munlockall | different | Succeed and lock nothing: memory may go to the computer's swap. Said once on the console. |
| remap_file_pages | different | Puts another part of a shared file at the pages. In a program that shares memory between processes it is refused with EINVAL. |
| sbrk, brk | full | Any size, up and down, apart from malloc's memory; after 16 MiB it may continue in a new stretch. |
| getcontext, setcontext, makecontext, swapcontext, ucontext.h | full | On the caller's stacks, with uc_link and signal masks, in both builds; a context that has started stays in its thread. |
| Many fibers on stacks of the program's own | limit | Thousands run; a Ruby program with 100 threads of hundreds of fibers each still crashes (SIGSEGV), cause not found. |
| getcontext taken as a function pointer | limit | Answers ENOSYS: the name is a macro in ucontext.h. |
| sys/ucontext.h, ucontext_t in signal handlers | different | The type compiles; uc_mcontext holds no registers. |
| getentropy | full | Up to 256 bytes, EIO past that. |
| -fstack-protector, __stack_chk_guard | full | A written-over frame ends the program by SIGABRT. |
| _FORTIFY_SOURCE: the __*_chk functions | full | An overrun a check sees ends the program, saying "buffer overflow detected". |
| __register_atfork | full | The same as pthread_atfork. |
| gnu_get_libc_version | different | Absent, so configure scripts take the musl way. |
| fork in the exceptions build | limit | Define _WASI_FORK_AS_VFORK: fork is then vfork, right for children that only exec or _exit. |
| mallinfo, mallinfo2, malloc_stats, malloc_info | full | Counted from the allocator. |
| mallopt | different | Takes every setting and changes nothing. |
| malloc_trim | different | Answers 0: a program's memory does not shrink. |
| Constructors, destructors, thread-local data in a library | full | Constructors run at load in order; thread-local destructors at thread end; each thread has its own copy. |
| C++ exceptions and dynamic_cast across a library | full | As in one program. |
| dlopen(NULL), RTLD_DEFAULT, RTLD_NOLOAD, RTLD_NODELETE, dlerror | full | As on Linux; dlerror names the file or symbol. |
| MAP_SHARED of a file: open mode and descriptors | full | EACCES for a descriptor not open for it; mapping costs no descriptor per mapping. |
| fork in a program with shared libraries (the forkpic build) | full | fork, vfork, setjmp and contexts work in and through libraries, for C: WASIXCC_PIC=yes WASIXCC_WASM_EXCEPTIONS=no. |
| fork while a library's constructors run | different | Answers ENOTSUP, in constructors run by dlopen and in those of a library the program was linked with. |
| a library built another way, in a forkpic program | different | dlopen refuses it and says so: every library is built for forkpic too. |
| C++ with both fork and shared libraries | full | As on Linux, exceptions across libraries included; the libraries are built with `wasix++` in the forkpic build. |
| dynamic_cast across a library, in forkpic | full | Works also for a class whose description the program and the library each hold. |
| a library linked with -lc, in forkpic and pic | full | Takes the C library from the program: one allocator and one set of streams. |
| shmat from a library, in forkpic | full | Attaches as anywhere, while the program has one thread. |
| sharing memory once there are threads, in a forkpic program that loads its sharing code | different | Define `__orivon_shared_always` in the program, or what its libraries map after threads start is each process's own. |
| numpy with fork | limit | numpy's sources catch C++ exceptions, so it cannot be built with fork; it builds only without. |
| recursion deeper than the engine's own call stack | different | SIGSEGV earlier than on Linux in a build with fork, and a check of the C stack's depth does not see it coming. |
| `dynamic_cast`, `typeid`, `catch`, `std::any` across libraries | full | As on Linux, with libraries loaded `RTLD_LOCAL` or `RTLD_GLOBAL`, in every build. |
| `--spill-pointers` with libraries and `fork` | full | A conservative collector finds pointers that only a local holds. |

## Which build to take

Take the build with exceptions; with shared libraries, `pic`; with `fork`, `fork`; with both, `forkpic`, which is the largest and, in
code that calls much, the slowest.

## What each build costs

Measured on one machine with the host in Node, at `-O2`; times vary by a third from run to run.

| | eh | fork | pic | forkpic |
|---|---|---|---|---|
| a program that prints one line | 60 KB | 93 KB | 858 KB | 1.3 MB |
| starting it, Node's own start included | 0.22 s | 0.23 s | 0.40 s | 0.51 s |
| recursion through a function pointer | 1 | 1.3 | 1.3 | 1.9 |
| a loop of calls through pointers | 1 | 1.7 | 1.1 | 1.8 |
| loops over memory, sorting | 1 | about 1 | up to 1.4 | up to 1.4 |
| 100 million calls of a function in a library | none | none | 0.3 to 0.45 s | 0.55 s |
| `fork` and `waitpid` | none | 3 ms | none | 13 ms |

A forked child also loads each library again, so `fork` costs more the more there are.

## Why a program that catches cannot fork

`fork` works by rewriting the program with Binaryen's asyncify pass, which saves a function's locals to memory, returns out of every
frame and later rebuilds them. That pass first flattens each function, and Binaryen's Flatten pass stops (`Flatten.cpp`, unreachable) at
`try_table`, the instruction C++ `catch` compiles to. To allow both, Binaryen would have to flatten `try_table` and its branches, rebuild a
frame that was inside a `try` by entering the `try` again, and keep an `exnref` alive across a fork, which linear memory cannot hold: it
would need a table of its own.

PostgreSQL 17 (17 MB) runs in forkpic with its real modules: 215 of 218 regression tests pass, the three others for time zones the
machine's data lacks or writes differently; three more, which recurse thousands of calls deep, are left out.
`programs/serve/postgres.sh`.
