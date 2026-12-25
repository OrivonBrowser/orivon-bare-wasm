# The public suites on the whole

| Suite | Source | Count, 23 December 2026 (library af21bb68 plus the newer base, on 4 busy cores) |
|---|---|---|
| musl `libc-test`, `src/functional` and `src/regression` | `git.musl-libc.org/libc-test`, or a mirror of it | 110 of the 117 that pass on the Linux measured on (22 more do not pass there) |
| Open POSIX conformance | `testcases/open_posix_testsuite` in `linux-test-project/ltp` | 1375 of the 1426 that pass on the Linux measured on, all nine parts |
| LTP system call and IPC tests | `testcases/kernel/syscalls` in the same, listed in `../suites/ltp.list` | Parts 1 and 2 (folders a to c) run again: 26 of the 41 that pass on Linux; parts 6 to 9 (p to z, `ipc`): 219 of 313. The failures are in the tables below |

The Linux half of every test runs inside the sandbox of `libc/test.sh`: a test may signal every process it can see.

## Servers, databases and event libraries, their own tests

23 December 2026, host 74da5491 and library f895142ba6 or one merge older, on 4 cores shared with other builds (load 20 to 60). Recipes are
in `programs/`; counts are of the tests that pass on the Linux measured on.

| Program | On the host | What is left, by cause |
|---|---|---|
| zlib 1.3.1 | its test passes | nothing |
| libuv 1.51.0 | 411 of 420 in the best run; 400 of 420 in the last, at load 40 (recipe `serve/libuv.sh`) | host: urgent data, multicast, `/dev/tty`, birth time, `dlerror`, `dlsym` of `pwritev`, a late 1-byte write. Of the last run's others, run alone three times: 4 pass, `run_nowait`, `loop_stop`, `shutdown_eof` sometimes fail, `timer_from_check`, `idle_starvation` fail (load, provisional: both passed earlier) |
| libevent 2.1.12 | 312 of 312 | one test needs `ORIVON_CALL_CASTS=1`; two timing tests pass on retry |
| c-ares 1.34.5 | 600 of 603 | `orivon.net` reports no ICMP error; one socket-counting test fails under this load |
| libev 4.33 | no suite; 200 clients answered | nothing |
| dnsmasq 2.91 | 8 of 8 | nothing |
| iperf3 3.19.1 | 5 of 5 | nothing |
| mosquitto 2.0.22, broker tests | 118 of 129 | the test expects this computer's host name (9 bridge tests), measures the process's memory (1), or wants TLS, not built (1) |
| memcached 1.6.39 | not counted | `testapp` cannot start the server by `execv` here; Linux: 113 files pass |
| SQLite 3.50.4, `testfixture` | 79 of the 99 lock, WAL, mmap, pager and I/O files run | 17 end at the time limit under load; 3 `walcrash` files not run again after the recipe was mended. The other 1,050 files are not run |
| Redis 7.4.1, `runtest` | 19 units run: 316 tests pass, 8 fail | rebinding a port with connections open; a benchmark over a Unix socket between two runs of the host; the rest not looked into |
| nginx 1.30.4, nginx-tests | partial: 64 files pass of the first 66 run | `h2_http2.t` ends early under load, not looked into |
| PostgreSQL 17.2, `make check` | 200 of 203 run; 18 not reached in 7000 s | `timestamptz` fails on Linux too; `json`, `jsonb` need a deeper stack. The isolation suite was not run; one run only |
| Rust with tokio and mio | as `programs/lang-rust-cpp/STATUS.md` | toolchain crates: `tokio::signal`, piped stdin of `std::process` |

## What fails in libc-test, by what a program notices

| What a program notices | Tests | Cause |
|---|---|---|
| Unless started with `ORIVON_PREEMPT=1`, a thread that only computes is not cancelled | `pthread_cancel` | Engine |
| A test that fills the whole address space does not finish | `malloc-oom`, `setenv-oom`, `pthread_create-oom` | A reservation that is never written still commits memory here. `RLIMIT_AS` and `RLIMIT_DATA` act |
| Many children at once: `fork` answers `EAGAIN` | `raise-race` | 64 programs at most |
| Atomics on memory from a `malloc` that hands out unaligned addresses trap | `flockfile-list` | Engine; the program's own `malloc` breaks the C rule |
| Ten threads take over half a second to start on a loaded machine, so a short timed wait gives up (now and then) | `pthread_cond-smasher` | Host. Starting a thread starts a Worker |

A null pointer given to a host call is `EFAULT`. A wrapper that works inside the program, such as one that measures a
path first, has no fault to give.

## LTP system calls, folders a to l

`libc/test.sh --suite ltp` over `testcases/kernel/syscalls`, the folders `a` to `l` and the `ipc` folder, on LTP 20260130:
215 of the 312 programs that pass on the Linux measured on, run as an ordinary user, pass here (351 more do not pass there). LTP's own library is built with
the second numbers a 32-bit kernel gives the calls that carry a time, since every time here is 64 bits.

Whose a failure is: **library** (this repository), **host**, **engine** (WebAssembly or the JavaScript engine) or **test**
(it assumes something this system does not have, such as another layout of a structure).

### A program may notice

| Test | Cause | Whose |
|---|---|---|
| `clone02`, `clone08`, `kcmp03` | `clone` with sharing flags and no thread answers `EINVAL` | library, engine |
| `fork07` | No more than 64 programs at once: `fork` answers `EAGAIN` | host (a limit) |
| `fcntl14` | Thousands of forks in a row take longer than the test's time: starting a program is slow here | host |
| `kill10`, `epoll-ltp` | Stress of many processes or descriptors does not end in the test's time | host |
| `futex_cmp_requeue01` | A waiter moved to another futex shared between programs is not woken by a wake on that one | host |
| `link05`, `epoll_wait04` | A thousand links, or a wait of no time, take longer than the test allows on a busy machine | host |
| `accept02` | Joining a multicast group on a stream socket answers `ENODEV` | host |
| `epoll_wait02`, `epoll_pwait03`, `clock_nanosleep02` | A short sleep ends a fraction of a millisecond later than Linux's | engine |
| `io_cancel01`, `io_destroy02`, `io_getevents01`, `io_setup02`, `io_submit02`, `io_submit03` | They read the kernel's build options, and the `io_*` calls answer `ENOSYS` | host |

### A program would hardly notice

| Test | Cause | Whose |
|---|---|---|
| `abort01`, `kill11` | No core dump, so the status never carries its bit | engine |
| `chdir04`, `chroot03`, `fchmodat02`, `lstat02`, `capget02`, `getcpu02`, `epoll_wait03`, `epoll_pwait04`, `epoll_ctl02`, `fcntl13`, `getsockname01`, `getpeername01` | A pointer into protected or wrong memory is read or written where Linux answers `EFAULT` | engine |
| `getcwd01`, `gettimeofday01` | The same, and the program traps: the pointer is past its memory | engine |
| `add_key02`, `add_key04`, `keyctl01`, `keyctl03`, `keyctl04`, `keyctl06` | No kernel keyrings: `ENOSYS`, as a kernel built without them | host |
| `process_vm_readv02`, `process_vm_readv03`, `process_vm_writev02`, `kcmp01`, `kcmp02` | One program may not look into another's memory or tables | host |
| `close_range02`, `clone10` | `clone3` answers `ENOSYS`, as before Linux 5.3; programs fall back to `clone` | host |
| `accept03` | `accept` on an `O_PATH` descriptor answers `ENOTSOCK` for `EBADF` | host |
| `getpgid01` | There is no process 1 | host |
| `epoll_wait06` | A full pipe is writable once 4 KiB are free; the test expects a page of `getpagesize` (64 KiB) | host |
| `ioctl07` | The entropy count is not told by `ioctl` | host |

### The test's own assumptions

| Test | Cause |
|---|---|
| `eventfd01` to `05`, `fcntl38`, `fcntl39`, `ioctl_pidfd02` to `05` | They read the kernel's build options, which are not told here |
| `clock_nanosleep04`, `futex_wait_bitset01`, `getrlimit03` | The first number is given a 32-bit timespec or limit; every time and limit here is 64 bits |
| `gethostbyname_r01` | A name too long to exist answers "not found" before "buffer too small" |
| `clock_nanosleep01`, `getrandom05`, `arch_prctl01`, `cachestat02`, `file_attr04`, `fcntl34`, `fcntl36`, `fcntl40`, `futex_waitv01` to `03`, `futimesat01`, `ioctl10`, `ioctl_ns02` to `04`, `ioctl_pidfd01`, `listmount04`, `lseek11`, `lsm_list_modules01` | They skip themselves here: a newer kernel, namespaces or a call not asked for |

## Open POSIX conformance, all areas

1375 of the 1426 that pass on the Linux measured on, as an ordinary user (137 more do not pass there). One test,
`pthread_cond_broadcast/2-3`, ends only in time on a quiet machine: it starts 240 programs, each `fork` takes about
0.15 s when four cores are busy, and it takes 36 to 39 s against the 40 s limit. Run it in slices with `../suites/parts/run.sh open-posix 1` to `9`.

| What a program notices | Tests | Cause, and whose |
|---|---|---|
| Unless started with `ORIVON_PREEMPT=1`, a thread that only computes is not interrupted by a signal or a cancellation (all pass with it) | `pthread_setcanceltype/1-1`, `pthread_spin_lock/1-1 3-1 3-2`, `timer_create/10-1 11-1`, `pthread_once/6-1`, `pthread_equal/2-1`, `pthread_mutex_trylock/4-3`, `pthread_mutex_init/1-2 3-2`, `pthread_cond_broadcast/4-2`, `pthread_cond_signal/4-2`, `pthread_create/11-1`, `pthread_atfork/3-3` | Engine. The option rewrites loops to look. A program notices when it relies on it |
| A forbidden read or write of mapped memory does not fault | `mmap/6-1 6-2 6-3 11-2 11-3`, `munmap/1-1 1-2` | Engine. Only a program that relies on the fault notices |
| A thread stack has no guard, and a stack grows past its size | `pthread_create/1-5 3-2` | Engine |
| Very many threads or processes at once: 512 threads, 64 processes | `pthread_cond_broadcast/1-2`, `pthread_cond_timedwait/4-2`, `shm_open/23-1` | Host limit |
| Mapping a shared file thousands of times is slow | `mmap/10-1` | Host. Each mapping is several calls |
| Asynchronous requests have finished before the program looks, so none is left to cancel or wait for | `aio_suspend/1-1 4-1 9-1`, `aio_cancel/3-1 4-1 6-1` | The test: it needs a slow disk |
| `aio_cancel` cancels a write that is under way, where glibc answers that it could not | `aio_cancel/5-1 7-1` | Library (musl). Both answers are POSIX |
| Locking a lock twice, or joining a detached or joined thread, gives no error | `pthread_rwlock_wrlock/3-1`, `pthread_detach/1-2 4-2`, `pthread_join/6-2` | Library (musl). Only a program with that mistake notices |
| Priority ceilings are kept and read back and schedule nothing | `pthread_mutex_getprioceiling/*`, `pthread_mutex_setprioceiling/1-1` | Library. Realtime programs, and `pthread_rwlockattr_setkind_np` users, fail to build |
| `mlockall` reports nothing locked | `mlockall/3-6 3-7` | Host. No memory is paged out, so nothing is lost |
| Not a fault of the host | `mq_timedsend/5-1 5-2` (shifts a 32-bit number by 63), `fork/7-1` (needs `gencat`), `sigaltstack/9-1` (starts itself by its build name) | The test |

## LTP system call tests, folders p to z, ipc and pipeio

LTP 20260130, `syscalls/p*` to `z*`, `syscalls/ipc` and `ipc/pipeio`: **219 of the 313 that pass on the Linux measured on,
as an ordinary user, pass here** (261 more do not pass there, most for want of root, and are not counted). Run as
`../suites/parts/run.sh ltp 6` to `9`. A program's name is matched alone there, so `syscalls/u` no longer takes in those
of other folders that include `syscalls/utils`. The folders m to o are not in this count.

Of the 94 that fail, none is one an ordinary user on Linux fails too; 14 are this system's, 47 are a limit of WebAssembly,
of a web page or of the host, and 33 are the test or the machine it expects.

### This system's (14)

| What a program meets | Whose | Tests |
|---|---|---|
| There is no process 1 | host | pidfd_send_signal02 |
| `personality(STICKY_TIMEOUTS)` is not there | host | personality02 |
| Kernel keyrings are not there: `ENOSYS`, as a kernel built without them | host | request_key01 to 06 |

`tgkill01` passes or does not pass on this Linux run by run, so it is not counted. Run alone, a signal to one thread also
wakes the others asleep on the same futex word, which then answers 0: Linux allows a spurious wake, the test does not.

### A limit of WebAssembly, of a web page or of the host (47)

| What a program meets | Tests |
|---|---|
| No page protection, and address 0 and any address inside the memory can be read and written: a bad or null pointer given on purpose is used, not answered `EFAULT` | pipe05, prctl02, preadv202, pwritev202, read02, readv02, recvfrom01, recvmmsg01, rt_sigaction02, rt_sigprocmask02, sched_getaffinity01, select03, semctl03, sendfile04, setrlimit05, sigpending02, sigsuspend02, socketpair01, sockioctl01, statfs02, statvfs02, statx03, timerfd_gettime01, timerfd_settime01, uname02, unlink07, write03, write05, writev02, writev05, writev07 |
| Processor time is not measured inside a loop that makes no call | setrlimit06, times03 |
| A timed wait ends about 0.5 ms late (fails alone as well as under load) | poll02, pselect01, prctl09, select02 |
| No core dump | waitid10 |
| No remapping of pages inside a mapping | remap_file_pages02 |
| 64 programs at once, 1024 descriptors each | pipe13, pipe15 |
| One program cannot trace or count another: `ptrace`, `perf_event_open` | ptrace01, ptrace03, ptrace05, ptrace06, perf_event_open01 |

### The test's own assumptions, or what the machine lacks (33)

| Cause | Tests |
|---|---|
| passes a 32-bit kernel's structures to a raw system call; here they hold 64-bit time under every number | select04, ppoll01, setitimer01, timerfd01, timer_settime03 |
| reads the kernel's build configuration | sendmsg03, sendto03, setsockopt05, setsockopt07, setsockopt08, setsockopt09, timer_create02 |
| expects glibc's headers: `PIPE_BUF` without `<limits.h>`, the members of `struct sigevent` | pipe11, timer_create03 |
| needs another processor or an older call (`sysfs`, `ustat`, `profil`), and says so | prctl10, profil01, ptrace07, ptrace08, ptrace09, ptrace10, signal06, sysfs01 to 05, ustat01, ustat02 |
| takes a pipe's page or the page size to be 4 KiB (`getpagesize` answers 64 KiB) | pipe2_04, remap_file_pages01 |
| calls a function through a pointer of another type (`ORIVON_CALL_CASTS=1` runs such programs) | prctl08 |
| `ulimit` answers in a 32-bit `long`, where no limit reads as -1 | ulimit01 |
| a race run a million times does not end in the 40 seconds a program is given: a call costs more here | timerfd_settime02 |

What the harness is told: LTP reads the clock through a raw system call and takes a 32-bit kernel's shape unless it
knows the second numbers (403 to 423), so `libc/suites/ltp.list` names them.

## LTP, the older causes for folders m to o

From the run of m to z before the count above, kept for the folders it does not take in (m to o); a test of p to z
named here is judged by the tables above.

### Older: A program can notice (a real program notices: yes)

| Cause | Whose | Tests |
|---|---|---|
| `SHUT_RD`, `SHUT_WR` and `SHUT_RDWR` are 1, 2 and 3 here, so a literal `shutdown(fd, 1)` or `shutdown(fd, 2)` shuts the other direction | library | send01, sendto01 |
| a shared mapping of 8 MiB written by a child is not all there after `msync` | host | mmap21 |
| the test declares `getipckey` otherwise than the library defines it, which is a trap in WebAssembly | the test | mremap04 |
| `MREMAP_FIXED` on a `MAP_SHARED` file mapping answers EINVAL in the builds with fork, where the mapping is one the family shares | host | mremap06 |
| 64 programs at once; the next `fork` answers EAGAIN | host limit | pipe13 |
| the semaphore limits are lower than Linux's | host limit | semget05, shmctl03 |
| a sealed memfd can still be mapped writable | library | memfd_create01 |
| a signal handler gets a null `ucontext` | library | rt_sigqueueinfo01 |
| a signal to one thread wakes every thread asleep on the same word; a `futex` wait ended by a handler returns 0, not EINTR | host; Linux allows spurious wakes, pthread's own waits look again | tgkill01 |
| processor time is counted between system calls, so `RLIMIT_CPU` and `times` are late or coarse | engine | setrlimit06, times03 |
| a timed wait ends 0.1 to 1 ms later than on Linux on a busy machine | engine | nanosleep01, poll02, pselect01, prctl09 |

### Older: Memory the browser cannot protect or describe (engine) (a real program notices: rarely)

| Cause | Whose | Tests |
|---|---|---|
| no page protection: PROT_NONE, read-only and unmapped pages can still be read and written | engine | mmap05, mmap13, mmap18, mprotect01, mprotect02, mprotect03, mprotect04, munmap01, sendfile04, write03 |
| no fixed addresses, no residency, no locked-page accounting, no `sbrk` for large blocks | engine | mmap04, mincore01, mincore03, munlockall01, mallinfo02, msync03, remap_file_pages01, remap_file_pages02 |
| `/proc` has no `smaps`, `pagemap` or `/proc/1` | host; diagnostic programs only | mlock05, mmap12, pidfd_send_signal02 |
| no core dump | engine | waitid10, waitpid01 |

### Older: A wrong or out-of-range argument answered differently (only a program with a bug sees it) (a real program notices: no)

| Cause | Whose | Tests |
|---|---|---|
| a bad or null pointer that lies inside the program's memory is read or written; one outside may trap | engine | pipe05, preadv202, pwritev202, recvfrom01, recvmmsg01, rt_sigaction02, rt_sigprocmask02, select03, setrlimit05, sigpending02, sigsuspend02, socketpair01, sockioctl01, statfs02, statvfs02, statx03, openat203, timerfd_gettime01, timerfd_settime01, uname02, unlink07, write05, writev01, writev02, writev05, writev07, mq_timedreceive01, mq_timedsend01, name_to_handle_at02 |
| another errno, or success, where Linux refuses an odd argument | library or host | mq_notify02, sched_setscheduler01, sched_getaffinity01, settimeofday02, sync_file_range01, splice07, tee02, open13, timer_gettime01, waitpid04, wait403, ulimit01, tgkill02, readahead01, read02 |
| `SIG_ERR` and `SIG_IGN` are functions, not -1 and 1; the test compares with the numbers | test itself | signal01, signal02 |

### Older: Not built here; the program is told so (a real program notices: rarely)

| Cause | Whose | Tests |
|---|---|---|
| ENOSYS or EPERM: kernel keyrings, `ptrace`, `perf_event_open`, `sched_getattr`, `sysfs`, `ustat`-like numbers, `mseal`, `profil` | host | request_key01, request_key02, request_key03, request_key04, request_key05, request_key06, ptrace01, ptrace03, ptrace05, ptrace06, ptrace07, ptrace08, ptrace09, ptrace10, perf_event_open01, sched_getattr02, sysfs01, sysfs02, sysfs03, sysfs04, sysfs05, mseal01, mseal02, profil01 |
| no file handles: `name_to_handle_at` answers EOPNOTSUPP, as a file system without them | host | name_to_handle_at03 |
| a `/proc/PID` folder is not a pidfd | host | pidfd_send_signal01 |
| `personality(STICKY_TIMEOUTS)` changes nothing | host | personality02, prctl02 |
| `vmsplice` with `SPLICE_F_NONBLOCK` answers EOPNOTSUPP or waits | host | vmsplice01, vmsplice04 |
| `readlinkat` with an empty path answers ENOTDIR | library | readlinkat01 |

### Older: The test's own assumptions, or what this machine lacks (a real program notices: no)

| Cause | Whose | Tests |
|---|---|---|
| passes the 32-bit kernel's structures to a raw system call; here the structures have 64-bit time under every number | test itself | select02, select04, ppoll01, setitimer01, timerfd01, timer_settime03 |
| expects glibc's `nftw`, header contents or `struct sigevent` members; musl differs on Linux too | test itself | nftw, nftw64, pipe11, sendto03, setsockopt07, setsockopt09, timer_create03, ustat01, ustat02, pipeio |
| reads the kernel's build configuration | test itself | sendmsg03, setsockopt05, setsockopt08, timer_create02 |
| takes a pipe's page to be `getpagesize()`, 64 KiB here | test itself | pipe2_04 |
| calls a function through a pointer of another type (`ORIVON_CALL_CASTS=1` runs such programs) | test itself | prctl08 |
| answers TCONF here: the test knows no `wasm32`, or finds too little to work with | test itself | mallinfo2_01, memfd_create04, pipe15, prctl10, signal06 |
| gives `semctl` a bad union and expects EFAULT | engine | semctl03 |

### Older: Not explained (a real program notices: not known)

| Cause | Whose | Tests |
|---|---|---|
| `membarrier` offers no command, where the test wants the global barrier always | engine: a running thread cannot be made to fence | membarrier01 |

What the harness is told: LTP reads the clock through a raw system call and takes a 32-bit kernel's shape unless it
knows the second numbers (403 to 423), so `libc/suites/ltp.list` names them.

## LTP system calls, folders d to o, measured again (23 December 2026)

LTP 20260130, `libc/suites/parts/run.sh ltp 3`, `4` and `5`, library 4942723c90 and host fe955e0b7, on 4 cores shared with other builds.
These rows stand in place of the older ones for folders `d` to `o` in the two sections above.

**272 of the 369 programs that pass on the Linux measured on pass here**; 394 more do not pass on that Linux as an ordinary
user (most need root). Three of the 272 were run alone: two had only been slowed by the load, one was mended after the
full run. Of the 97 left: 20 ask for something not built here, 42 meet a limit of WebAssembly or of a web page, and 35
assume something of the machine or of themselves.

### Not built here, and the program is told so (20)

| What a program sees | Tests |
|---|---|
| Linux AIO (`io_setup`, `io_submit`) answers `ENOSYS`, as a kernel built without it | `io_cancel01`, `io_destroy02`, `io_getevents01`, `io_setup02`, `io_submit02`, `io_submit03` |
| No kernel keyrings: `ENOSYS` | `keyctl01`, `keyctl03`, `keyctl04`, `keyctl06` |
| `kcmp` of another program answers `EPERM`; `clone` with sharing flags and no thread is refused | `kcmp01`, `kcmp02`, `kcmp03` |
| `mseal` answers `ENOSYS`; no file handles (`EOPNOTSUPP`, as such a file system) | `mseal01`, `mseal02`, `name_to_handle_at03` |
| There is no process 1 | `getpgid01` |

### Limits of WebAssembly or of a web page (42)

| Limit | What a program sees | Tests |
|---|---|---|
| No pointer faults | A bad pointer inside memory is read or written where Linux answers `EFAULT`; one outside may end the program | `epoll_pwait04`, `epoll_wait03`, `fchmodat02`, `fcntl13`, `getcpu02`, `getpeername01`, `getsockname01`, `gettimeofday01`, `lstat02`, `mq_timedreceive01`, `mq_timedsend01`, `name_to_handle_at02`, `openat203`, `semctl03` |
| No page protection | `PROT_NONE`, read-only and unmapped pages can be read and written | `mmap05`, `mmap13`, `mmap18`, `mprotect01`, `mprotect02`, `mprotect03`, `mprotect04`, `munmap01`, `memfd_create01`, `msync03` |
| No fixed addresses or residency | No `MAP_FIXED` moves inside a file mapping, no `smaps` or `pagemap`, big blocks are not from `brk` | `mmap04`, `mmap12`, `mincore01`, `mincore03`, `mlock05`, `munlockall01`, `mallinfo02`, `mremap06` |
| Coarse timers | A short timed wait ends 0.3 to 1 ms later than on Linux | `epoll_pwait03`, `epoll_wait02`, `nanosleep01` |
| A process is a Worker | Starting one takes milliseconds, and 64 run at once | `epoll-ltp` (passes given 2 minutes), `fcntl14`, `fork07` |
| A call to the host takes tens of microseconds | A race test that repeats two calls until they collide runs past its time | `inotify09` |
| No moving of futex waiters | A requeue wakes them, and they look again | `futex_cmp_requeue01` |
| No barrier in another thread | `membarrier` offers no command, and a program falls back to its own fences | `membarrier01` |

### The test's or the machine's (35)

| Cause | Tests |
|---|---|
| Reads the kernel's build configuration | `eventfd01` to `05`, `fcntl38`, `fcntl39`, `ioctl_pidfd02` to `05` |
| Skips itself: a newer kernel, namespaces, or no number for `wasm32` | `fcntl34`, `fcntl36`, `fcntl40`, `file_attr04`, `futex_waitv01` to `03`, `futimesat01`, `ioctl10`, `ioctl_ns02` to `04`, `ioctl_pidfd01`, `listmount04`, `lseek11`, `lsm_list_modules01`, `mallinfo2_01`, `memfd_create04` |
| Gives a raw call a 32-bit structure; here every time and limit has 64 bits | `futex_wait_bitset01`, `getrlimit03` |
| Expects glibc's answers, or a page of 4 KiB | `gethostbyname_r01`, `nftw`, `nftw64`, `epoll_wait06` |

Mended on the way, each with a C test: a forked child that only called `pause` was ended by a signal it had a handler
for; a process just sent a signal read as asleep in `/proc`, so a parent could look before it had acted; a sealed memfd
could be mapped for writing; `getrandom` took any flag; `mincore` of a shared range past the last address ran on;
`getcwd` as a raw call answered `EFAULT` for `ERANGE`; `/proc/sys/kernel/sem` and `msgmni` named limits higher than
the real ones. a signal kept for a child not ready for it left it reading as asleep, so two could become one. `mremap04` failed only because the list linked another library than LTP's Makefile does.

## Mended since those counts

`send02`, `waitpid01`, `signal01`, `signal02`, `tgkill02`, `kill11`, `open13`, `mq_notify02`, `ioctl07`, `accept03`,
`pidfd_send_signal01` and `sched_getattr02` pass, each run by name. `tgkill01` does not: a signal to one thread also
wakes the others asleep on the same futex word, which then answers 0. Linux allows that of a futex wait; the test does not.
`poll02` and `pselect01` end about 0.3 to 0.5 ms later than on Linux; a shorter host timer changed nothing that could be
measured. `times03` and `setrlimit06` need processor time counted inside a loop that makes no call.

## The shells and the everyday tools

Run on 23 December 2026, four cores, Node 24.11, each program's own tests. The counts are of what passes on the Linux
measured on. Most programs were built at library `c81f6220` and shim `0677e053` (the merge of fscalls, kit, longtab and
fixtures); bash, dash, ash and toybox were built and run again at library `963df22b`, shim `cd1687cf`.

| Suite | Passes on Linux | Passes here | What is left, by cause |
|---|---|---|---|
| bash 5.3 `tests/run-*` | 86 | 77 | No controlling terminal or locale data on either side; folders held at descriptors 3 to 6; processor time counted between calls |
| dash 0.5.12, BusyBox `ash_test` | 225 | 221 | Descriptors 3 to 6; a loop making no system call takes no signal; one test is slower than its time |
| BusyBox ash 1.36.1 `ash_test` | 315 | 311 | The same |
| zsh 5.9 `Test/*.ztst` | 58 | 52 | Bytes above 127 in the C locale; an unknown `strftime` letter; `D04parameter` ends by SIGSEGV in `paramsubst`, cause not found |
| toybox 0.8.12, carried | 1673 assertions | 1651 | `long` is 32 bits (awk shifts, `ls -i`); no `REG_STARTEND` (NUL in `sed`, `awk`); `ARG_MAX` of the C library; no sparse files; no `bzip2` carried; a busy loop takes no signal |
| BusyBox 1.36.1 `testsuite` | 895 names | 878 | The tools the tests compare with are toybox here (`ls`, `date -R`, `hostname -i`); no `bzip2` or `zip`; `errno` numbers; no process 1 |
| coreutils 9.7 | 466 | 407 | 53 skip; `ulimit -n` and descriptors 3 to 5; hard link of a symbolic link; no `strip`; a folder's size is 0 |
| sed 4.9 | 53 | 50 | 3 skip |
| grep 3.12 | 73 | 71 | A pattern nested too deep; 1 skips |
| gawk 5.3.2 | 560 | 558 | A file made outside a program has no mode; the order of a child's and a parent's lines |
| findutils 4.10.0, automake tests | 21 | 20 | `xargs` signal test |
| tar 1.35 | 204 | 179 | 23 skip; `--remove-files` with `-z` |
| gzip 1.14 | 30 | 27 | 2 skip; one `--help` check |
| diffutils 3.12 | 31 | 27 | 4 skip |
| m4 1.4.21 checks | 242 | 242 | |
| make 4.4.1, categories | 129 | 112 | Tests that call `/usr/bin/perl`; `ar`; `load` needs shared libraries; a symbolic link made outside the program |
| flex 2.6.4, scanners of its tests against Linux's | 44 | 44 | |
| bison 3.8.2, groups needing no compiler or Perl | 172 | 140 | All 32 write `*` for a character ASCII lacks, which is musl's `iconv` |
| util-linux 2.40.2, without root | 73 | 58 | 9 skip; `lslocks` names no holders; `waitpid`, `pipesz`, `setarch`; `lscpu` runs out of time |
| procps-ng 4.0.4, facts of `procps-tests.sh` | 37 | 37 | |

The runners: `programs/term/{bash,bison,flex}-tests.sh`, `programs/term-bash/{ash,zsh}-tests.sh`,
`programs/term-tools/{tests,make-tests}.sh`, `programs/serve/{busybox,util-linux,procps}-tests.sh`,
`shell/programs/toybox-tests.sh`. busybox.net, ftp.gnu.org and landley.net were out of reach: BusyBox came from Ubuntu's
copy with the same checksum, and toybox from the archive of its tag, which has another checksum than `build.sh` pins.
## Mended since those counts

`send02`, `waitpid01`, `signal01`, `signal02`, `tgkill02`, `kill11`, `open13`, `mq_notify02`, `ioctl07`, `accept03`,
`pidfd_send_signal01` and `sched_getattr02` pass, each run by name. `tgkill01` does not: a signal to one thread also
wakes the others asleep on the same futex word, which then answers 0. Linux allows that of a futex wait; the test does not.
`poll02` and `pselect01` end about 0.3 to 0.5 ms later than on Linux; a shorter host timer changed nothing that could be
measured. `times03` and `setrlimit06` need processor time counted inside a loop that makes no call.

## CPython 3.13.18 and its extensions (23 December)

`programs/lang/python.sh test-linux all` and `test-host all`; wheels with `python-wheel.sh`. Counts by file, causes and
what a developer meets: `programs/lang/STATUS.md`.

| Suite | On the host | On the Linux measured on |
|---|---|---|
| CPython's test files, build with fork (`wasm`) | 38271 passed over 481 files, before the files below were run again | 42666 for the same files |
| `os`, `subprocess`, `socket` on the newest base (build with fork and `dlopen`) | 310 / 0, 311 / 0, 502 / 2 | 310 / 0, 312 / 0, 463 / 0 |
| `multiprocessing`, `concurrent.futures` (build with fork and `dlopen`) | every file passes; `Pool(200)` is over the 64 programs | all pass |
| numpy 2.5.5 `linalg`, `fft`, `polynomial`, `random`, `lib`, `ma` | 11743 passed, 0 failed | not measured |
| numpy `_core` | 35644 passed, 6 failed (floating-point flags, CPU features) | not measured |
| markupsafe, msgpack, regex | 344 passed by `regex`, 239 by the other two, 0 failed | not measured |

## Language runtimes on the merged library, 23 December (each built from nothing on library 26a724db; Lua and Tcl again on the base merged at e7a3256a)

| Suite | Linux here | On the host | What is left, by cause |
|---|---|---|---|
| Lua 5.4.8, with its C modules | final OK | final OK | nothing |
| Lua 5.4.7, luasocket 3.1.0, per file | 30 of 30 | 29 of 30 | `setlocale` takes any name (musl) |
| Tcl 8.6.17 | 43627 pass, 5 fail | 43728 pass, 12 fail | as Linux, `/` owned by the user, ports under 1024, musl's `LANG=C`, a 10 ms timing |
| PHP 8.4.14, ext and sapi/cli | 62 of 8254 fail (with Zend) | 3319 pass, 60 fail | error numbers, 32-bit inodes, running in `/`, ports under 1024, built-in `cat` |
| Ruby 3.4.7 | btest 2011 of 2011 | chosen test-all files | `lang-ruby-php/STATUS.md` |
| Perl 5.40.3 | 2899 files, 1 fails | 940 of 948 files | `lang-perl/STATUS.md` |
| Guile 3.0.10 | 44040 pass | not run again | crashes calling a procedure (`lang-perl/STATUS.md`) |

## Programs' own tests: terminal, git and network programs (23 December)

Counts are of what ran; "host" is Node, wholly inside one program family unless said otherwise. Base af21bb68 merged up to
`claude/wg-join6`; the newest base was only built, not measured again.

| Suite | Linux here | Host | What is left, by cause |
|---|---|---|---|
| patch 2.8 | 46 | 46 of 46 | Nothing |
| diffutils 3.12 | 31 | 27 of 31, 4 skip | The 4 skip on the host |
| curl 8.15.0, cases 1 to 500 (native harness, client on the host) | 431 of 431 | 431 of 431 | Nothing |
| wget 1.25.0 (native harness) | testenv 47, tests 66 | testenv 46, tests 58 | As measured before: CSS recursion traps, `-N` sees this computer's file times |
| rsync 3.4.1 | 36, 10 skip | 30, 3 fail, 10 skip | `-R` parent time, symlink time column; hard links: a first hard link changes the old folder's time (different) |
| OpenSSH 10.0p1 in use | 8 of 9 | 9 of 9 | Linux's sandbox refuses a terminal |
| OpenSSH `regress/` | not run | 72 of 79 run, of 115 | `rekey`, `try-ciphers`, `sftp-resume`, `cert-userkey` pass 400 s; `exit-status-signal` waits on a left process; `reexec`, `forcecommand` not rerun after a harness mend |
| OpenSSL 3.5.2 `make test` (exceptions build) | not run | 129 recipes ok, 6 skip, 2 fail; the rest not run | `errstr` expects Linux's errno numbers (different); `rand` needs a program that forks, not linked |
| socat 1.8.0.3 `test.sh` | 286 ok, 5 fail | 253 ok, 16 fail | Built without OpenSSL and readline; literal Linux numbers for address families and `SOCK_SEQPACKET`; TCP self connect, multicast membership, IP option messages |
| git 2.51.0 `t/` (no chain lint) | 1012 of 1012 (recorded before) | 104 run: 93 pass, 1 fail, 10 ran past 600 s | `t1007` needs perl; 3 of the 10 had passed all and left a daemon; the machine was loaded |
| Vim 9.1, every second test file | 129 of 148 | 126 of 129 | `test_cmdline`, `test_termencoding`, `test_quickfix` (past 400 s) |
| tmux 3.5a `regress/` | 25 of 30 | 27 run: 23 pass | `capture-pane-hyperlink` needs dash; `format-strings`, `if-shell-error`, `input-keys` ran past 200 s |
| bash line editing (`term/interactive.sh`) | 22 of 25 | 22 of 25 | Same count |
| HAProxy 3.2.9 as a proxy | 6 of 6 | 6 of 6 | Needs `ORIVON_CALL_CASTS=1` |

## The libraries and what stands on them

Measured on 23 December 2026 with the recipes of `programs/lang-glib`, `programs/lang-media` and `programs/lang-rust-cpp`, on a busy machine of four
cores. "Linux" is what passes here with this computer's compiler; "here" is the same release built with this library and run on the host.

| Suite | Linux | Here | What is left, by cause |
|---|---|---|---|
| GMP 6.3 | 177 of 178 (1 skipped) | 177 | Three tests call through pointers of another type: the recipe starts them with `ORIVON_CALL_CASTS=1`. |
| ICU 76 (iotest, cintltst, intltest) | all | all | `TimeZoneTest` passes since a summer time named without dates has the United States' dates. |
| libffi (`libc/suites/libffi.list`) | 181 | 177 | Three call a closure through a pointer of another type; `promotion` did not end in the suite's time on a loaded machine. |
| libjpeg-turbo 3.1.1 | 331 of 331 | 323 of 323 | None. |
| libarchive 3.8.1 | 848 | 818 (full run plus a rerun of what zlib mends) | Windows locale names, no liblzma or OpenSSL, holes, a symlink hard link, one path near `PATH_MAX`; four fuzz and sparse tests and `bsdtar_test_copy` did not end in time. |
| libpng 1.6.44 | 32 of 32 | 31 of 32 | `pngvalid --size` recurses deeper than the engine's call stack. |
| SDL 2.32.8 | 17 of 17 | 17 of 17 | Two pass alone and not within SDL's 10 s on a loaded machine. |
| zlib-ng 2.2.4 | 70 of 70 | 3 of 3 | None. |
| Boost 1.88 | context 4, filesystem 16, interprocess 84, process 6, asio 142 | 4, 16, 82, 0, 142 | Two interprocess tests do not compile; process needs `fork()` and exceptions in one program. |
| libc++ 21, thread and filesystems | 412 | 407 | Load-sensitive thread tests, `RLIMIT_NPROC`, `call_once` does not build. `time` was not run. |
| D-Bus 1.14 | 290 results | 35 in `test/`, 7 of 7 in `test/name-test` | `test-bus` needs a group `bin`; three tests pass without their injected allocation failures, and did not end with them. |
| libxml2 2.13 | 9 of 9 | 5 of 9 | Four were stopped at 300 s on a loaded machine: run them again. |
| ImageMagick 7.1.1-47 | 50 | not finished | Stopped part way: 42 passed and 5 failed (two `cli-pipe` cases and three `validate` ones, not looked into). |
| FFmpeg 7.1.1 FATE | not run | not finished | The host build succeeds; about 200 targets had run without a failed comparison. |
| GoogleTest 1.15.2, PROJ 9.6.2, GLib 2.82, Cairo 1.18 | | not finished | GoogleTest and PROJ recipes changed and were not run to the end. |
