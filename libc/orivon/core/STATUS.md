# core

| name | status | what a program sees |
|---|---|---|
| `syscall` of an unknown number, from musl's Linux sources | full | It fails with `ENOSYS`, and the host names the number once. |
| `ioctl` `FIONREAD`, `TIOCINQ` | full | The bytes waiting in a pipe, socket, terminal or the rest of a file; `ENOTTY` elsewhere. |
| `ioctl` `FIONBIO`, `FIOCLEX`, `FIONCLEX` | full | The same as setting the flag with `fcntl`. |
| `ioctl` `FIOASYNC` | limit | The flag is kept, but no `SIGIO` is sent yet. |
| `sys/ioctl.h`, `bits/ioctl.h` | different | Linux's numbers and names; a request the host does not answer fails with `ENOTTY`. |
| `getuid`, `geteuid`, `getgid`, `getegid` | different | One ordinary user, 1000 and group 1000, whoever runs the browser. |
| `getresuid`, `getresgid` | full | The same user three times: real, effective and saved. |
| `getgroups` | full | Lists the user's own group, as Linux does for a user in no other. |
| `umask` | limit | Kept and copied to children and returned; new files do not yet take their permissions from it. |
| `dlopen` without shared libraries | limit | `dlopen` of a library answers NULL and `dlerror` says the program is linked statically. `dlopen(NULL)` and `dlsym` find what a program linked with `-rdynamic` exports. |
| `syscall(n, ...)` called by a program | full | See `jobs/STATUS.md`. |
| `malloc`, `calloc`, `realloc`, `aligned_alloc`, `posix_memalign` of 2 GiB or more | full | ENOMEM, as on 32-bit Linux; just under 2 GiB is allocated. |
| `malloc` in one thread while another maps memory or calls `sbrk` | full | No memory is given out twice. A program built with the kit 0.1.0 can get it twice, and has to be built again. |
| `errno` when `main` starts | full | It is 0. |
| `utimensat`, `futimens` with `UTIME_NOW`, `UTIME_OMIT` | full | Each time is set, stamped now or left alone, as asked. |
| `iconv`, `uselocale` | full | Text converts to and from UTF-8, and a thread's locale is its own. |
| Thread functions and signal handlers declared `f()` | full | They run, although wasm checks a function's type at an indirect call. |
| Another function pointer called with the wrong type | different | The program traps: wasm checks the type at every indirect call. |
| `pthread_mutex_destroy` of a shared mutex, `pthread_attr_getstack` of default attributes | full | Both return 0. |
| `RLIMIT_NPROC` | full | `fork` past the soft limit fails with `EAGAIN`. |
| Processes alive at once | limit | At most 64, the dead not yet waited for included. |
| `RLIMIT_NOFILE` | full | No new descriptor reaches the limit, and only the program's own count. |
| A program's first descriptor | full | It is 3: the folders paths are resolved from take no number (a program built with the published library has them at 3 to 5). |
| A program's own `malloc` | limit | A program that defines `malloc` itself may fail to link with "duplicate symbol". |
| `S_IFMT` and the other file type numbers, `IFTODT` | full | Linux's numbers; C++ `std::filesystem` calls a fifo or socket unknown, as its library is built with other numbers. |
| `s6_addr16`, `s6_addr32` | full | As on Linux. |
| `sysinfo`, `sys/sysinfo.h` | full | In every build. |
| `configure`, CMake and Meson checks for a function, `-fPIC`, in a build with fork | full | Checks answer as on Linux; `-fPIC` is taken and changes nothing. |
| `TCP_ESTABLISHED` and the other states, `SOCK_PACKET`, `SOL_PACKET`, `SOCK_DCCP`, `UNIX_PATH_MAX` | full | In the headers Linux has them in. |
| `malloc_trim`, `mallopt`, `mallinfo`, `malloc_stats` | full | A program may define its own. |
| Using 3 GB of memory | full | A program holds 3 GB in blocks of 1 GB, and past 4 GB gets ENOMEM and goes on. |
| `mmap` of 2 GiB or more | limit | ENOMEM once the memory has to grow that much; 32-bit Linux can map it. Just under 2 GiB works. |
| Memory given back by `munmap` or `free` | different | When memory is nearly full, each reuses what the other gave back, less up to 128 KiB a block. |
| A file mapped `MAP_SHARED` | different | Keeps one descriptor of the program's own, at 512 or above and closed at exec; a scan of all numbers finds it. |
