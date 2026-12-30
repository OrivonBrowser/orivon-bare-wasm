| name | state | what a program sees |
|---|---|---|
| shmget | full | As on Linux, for the programs one program starts. |
| shmat | limit | A segment has one address everywhere: asking for another is `EINVAL`. `SHM_RDONLY` takes writes, said once. |
| shmdt | full | As on Linux. |
| shmctl | full | Status, set, removal while attached, as on Linux. `SHM_LOCK` is shown in the mode and changes nothing else. |
| ftok | full | As on Linux. |
| sys/shm.h, sys/ipc.h | full | Both compile. |
| mmap: MAP_SHARED anonymous across fork | full | The child and parent see each other's changes at once. |
| mmap: MAP_SHARED of a file | limit | Seen at once by memory, `read` and `write`; written back on `msync`, `munmap`, exit and each second. `MAP_FIXED` onto shared memory is `EINVAL`. |
| mmap: two views of one file | limit | Both have one address, so each sees at once what the other writes. A view that has to be at another address (`MAP_FIXED` beside the first, as a mirrored ring buffer does, `mremap` of one of two, `remap_file_pages`) fails with `ENOMEM` and a line where either may be written, and `mprotect` that would let one of two read-only views be written with `EACCES`. |
| memfd_create, /dev/shm, shm_open with mmap | full | Every program that maps one sees the same bytes. |
| a memfd with `ORIVON_MEMFD_OWN=1` | limit | Mapped in the program's own memory, so no arena and no slower accesses; the host is told where (calls 10030, 10031; 10025 and 10026 in a program linked before them). Other programs do not see it, and a forked child has a copy. A second mapping of a part is that memory, one that reaches further too. |
| process-shared mutex, cond, rwlock, barrier, semaphore | full | Work between programs, as on Linux. |
| robust mutex | full | The next to lock gets `EOWNERDEAD` when the owner exits or is killed. |
| mremap of shared memory | limit | Grows in place where it can; shared with another program and unable to grow, it answers `ENOMEM`. |
| msync (MS_INVALIDATE too), mincore, madvise, posix_madvise on shared memory | full | As on Linux; `MADV_DONTFORK` is obeyed. |
| permission bits of objects in /dev/shm | full | `shm_open` answers `EACCES` by the object's mode, and `fchmod` changes it, as on Linux. |
| SIGBUS past the end of a mapped file | different | Memory past the file's end reads as zeros and is never written back; Linux sends SIGBUS past the last page. |
| mremap of shared memory | limit | Grows in place where it can; where it cannot and another program shares it, or `MREMAP_FIXED` is asked, it fails. |
| msync, mincore, madvise, posix_madvise on shared memory | full | As on Linux; `MADV_DONTFORK` is obeyed. |
| mprotect | different | Answers success and takes no access away: a write or read never faults. Said once on the console. |
| sharing with threads already running | limit | In a program with fork, a first writable shared mapping made while other threads run fails with `ENOMEM` and a line naming the cure. |
| sharing in the build without fork | limit | Mapping a named `/dev/shm` object without `__orivon_shared_always` fails with `ENOMEM` and a line. A memfd or file is a copy, said once, at a writable mapping: `read` and `write` of it by the program and those it starts agree with the memory at once, and it is in the file when the program ends, however it does. Another mapping of the same bytes in another program sees a store at `msync`, a read or write of the file, or within a second. |
| the same file range mapped twice, in the build without fork | limit | All mappings of a file up to 16 MiB have one place, with room beside them, so those that only overlap are one memory too; their protection is one, and `MAP_FIXED` over pages two of them have fails with `ENOMEM` and a line. For a larger file an overlapping mapping fails with `ENOMEM` where something else lies beside the first and either may be written. Two that are only read may be at two addresses: a write to the file is in both. |
| a mapped file on a host that does not follow it | limit | The library writes back at `msync` and `munmap`, through a descriptor of its own from 512 on. If the program closed that, nothing is written, and a line says so. |
| `syscall(SYS_shmat)`, `syscall(SYS_shmdt)` | limit | `ENOSYS` in a program that never calls `shmat` or `shmdt` itself. |
| `MAP_SHARED` at a fixed address or with `MAP_32BIT` | limit | Writable ones fail with `ENOMEM` and a line: nothing is shared at such an address. |
| when a program with fork takes the arena | full | At its first shared mapping or `shmat`, or before its first thread where it names `shm_open`, `sem_open` or `shmat`; a program that only names them and has one thread starts as it was built. One that makes a thread in a static constructor cannot take it then. |
| speed of a program that shares | different | Every memory access is checked: in Chromium about 1.1 to 1.8 times slower. Programs that never share pay nothing. |
| arena size | limit | All shared memory of a family fits in 1 GiB, and a program that shares has at most 3 GiB of its own. |
| a stack placed in shared memory | limit | A thread or context whose stack is inside a shared mapping faults on its first local kept in memory. |
| gettimeofday's time zone | full | Filled with zeros, as Linux does. |
| execv and execl after setenv | full | The new program gets the environment as it is now. |
| redis 7.4 | different | Builds with two compiler flags. Serves, saves with fork, rewrites its log and reloads. Raising the open files limit is refused. |
| nginx 1.27 | full | Built without PCRE and zlib, unpatched: two workers serve 200 parallel requests and keep-alive connections. |
| PostgreSQL 17 | different | `make check` 218 of 221, most of contrib and isolation pass. It can stop for minutes in a checkpoint. Modules must be linked in. |
| deep recursion | limit | The engine holds about 1 MB of calls, then SIGSEGV; Linux gives 8 MB. PostgreSQL in a page cannot stop runaway recursion itself. |
| RLIMIT_STACK, pthread_getattr_np | different | In a page they say 864 kB, not 8 MB, so that a program guarding its recursion stops before the engine does. |
| memfd sealed against writing | different | A writable shared mapping is refused with EPERM; mprotect on a read mapping is not refused. |
| A program's own `malloc` built on `mmap` | full | Runs: `mmap` keeps its bookkeeping out of that allocator. |
| `MAP_FIXED` over a mapping made when memory was full | full | Replaces it, as on Linux. |
