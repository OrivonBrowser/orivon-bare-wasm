# The public suites on the whole

| Suite | Source | Count, 23 December 2026 (library af21bb68 plus the newer base, on 4 busy cores) |
|---|---|---|
| musl `libc-test`, `src/functional` and `src/regression` | `git.musl-libc.org/libc-test`, or a mirror of it | 110 of the 117 that pass on the Linux measured on (22 more do not pass there) |
| Open POSIX conformance | `testcases/open_posix_testsuite` in `linux-test-project/ltp` | 1375 of the 1426 that pass on the Linux measured on, all nine parts |
| LTP system call and IPC tests | `testcases/kernel/syscalls` in the same, listed in `../suites/ltp.list` | 525 of the 727 that pass on the Linux measured on, in a browser tab. The failures are in the tables below |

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

## LTP in a browser tab

LTP 20260130, run in an Orivon tab by a runner that takes the command line of the host's own (`SHIM` names it). The Linux measured
on runs each program first, as an ordinary user; a program that does not pass there is not counted. A file call in a tab is a
round trip to the browser, 1 to 6 ms on a busy machine against 0.1 to 0.5 ms under Node, and a program is ended at 40 seconds.
Counts are from a machine of four cores with a load of 20 to 40. A system proxy in the browser's environment refuses every UDP
bind outside the loopback, so the tab is run with none.

**System calls and System V (`../suites/ltp.list`): 525 of the 727 programs that pass on the Linux measured on pass** (692 more
do not pass there). In parts (`../suites/parts/run.sh ltp 1` to `9`): 15 of 19, 21 of 35, 114 of 143, 95 of 133, 53 of 85,
61 of 99, 79 of 107, 60 of 77, 27 of 29.

### Not built here, and the program is told so

| What a program sees | Tests |
|---|---|
| Linux AIO (`io_setup`, `io_submit`) answers `ENOSYS` | `io_cancel01`, `io_destroy02`, `io_getevents01`, `io_setup02`, `io_submit02`, `io_submit03` |
| No kernel keyrings: `ENOSYS` | `add_key02`, `add_key04`, `keyctl01`, `keyctl03`, `keyctl04`, `keyctl06`, `request_key01` to `06` |
| One program cannot look into, trace or count another | `kcmp01`, `kcmp02`, `kcmp03`, `process_vm_readv02`, `process_vm_readv03`, `process_vm_writev02`, `ptrace01`, `ptrace03`, `ptrace05`, `ptrace06`, `perf_event_open01` |
| `clone` with sharing flags and no thread answers `EINVAL`; `clone3` answers `ENOSYS`, as before Linux 5.3 | `clone02`, `clone08`, `clone10`, `close_range02` |
| `mseal` is `ENOSYS`, file handles `EOPNOTSUPP`, `profil`, `sysfs` and `ustat` are not there | `mseal01`, `mseal02`, `name_to_handle_at03`, `profil01`, `sysfs01` to `05`, `ustat01` |
| There is no process 1; `personality(STICKY_TIMEOUTS)` changes nothing | `getpgid01`, `pidfd_send_signal02`, `personality02` |
| A multicast group on a stream socket answers `ENODEV` | `accept02` |
| `pipe2(O_DIRECT)` (packet mode) answers `EINVAL` | `pipe2_01` |

### Limits of WebAssembly or of a web page

| Limit | What a program sees | Tests |
|---|---|---|
| No pointer faults | A bad or null pointer inside the memory is read or written where Linux answers `EFAULT`; one outside may end the program | `capget02`, `chdir04`, `chroot03`, `epoll_pwait04`, `epoll_wait03`, `fchmodat02`, `fcntl13`, `getcpu02`, `getpeername01`, `getsockname01`, `gettimeofday01`, `lstat02`, `mq_timedreceive01`, `mq_timedsend01`, `name_to_handle_at02`, `openat203`, `pipe05`, `prctl02`, `preadv202`, `pwritev202`, `read02`, `readv02`, `recvfrom01`, `recvmmsg01`, `rt_sigaction02`, `rt_sigprocmask02`, `sched_getaffinity01`, `select03`, `semctl03`, `sendfile04`, `setrlimit05`, `sigpending02`, `sigsuspend02`, `socketpair01`, `sockioctl01`, `statfs02`, `statvfs02`, `statx03`, `timerfd_gettime01`, `timerfd_settime01`, `uname02`, `unlink07`, `write03`, `write05`, `writev02`, `writev05`, `writev07` |
| No page protection | `PROT_NONE`, read-only and unmapped pages can be read and written | `memfd_create01`, `mmap05`, `mmap13`, `mmap18`, `mprotect01` to `04`, `msync03`, `munmap01` |
| No fixed addresses, remapping or residency | | `mallinfo02`, `mincore01`, `mincore03`, `mlock05`, `mmap04`, `mmap12`, `mremap06`, `munlockall01`, `remap_file_pages02` |
| Coarse timers | A short timed wait ends 0.3 to 1 ms later than on Linux | `clock_nanosleep02`, `epoll_wait02`, `nanosleep01`, `poll02`, `pselect01`, `prctl09` |
| Processor time is counted between calls | | `times03` |
| A process is a Worker: 64 run at once, and starting one takes milliseconds | | `fork07`, `pipe13` |
| No moving of futex waiters, no barrier in another thread | A requeue wakes them; `membarrier` offers no command | `futex_cmp_requeue01`, `membarrier01` |

### Ended at the time limit (slow, not wrong)

`fcntl14`, `fork09`, `epoll-ltp`, `inotify11`, `link05`, `open04` (its checks pass; removing 1024 files takes the rest),
`setrlimit06`, `timerfd_settime02`, and on a loaded machine `epoll_pwait03` and `select02`. `inotify05` asks for more events
than it gets in its time. `futex_wait05` wakes late under load.

### The test's own assumptions, or what the machine lacks

| Cause | Tests |
|---|---|
| Reads the kernel's build configuration | `eventfd01` to `05`, `fcntl38`, `fcntl39`, `ioctl_pidfd02` to `05`, `sendmsg03`, `sendto03`, `setsockopt05`, `07`, `08`, `09`, `timer_create02` |
| Skips itself: a newer kernel, namespaces, another processor, no number for `wasm32` | `arch_prctl01`, `cachestat02`, `clock_nanosleep01`, `fcntl34`, `fcntl36`, `fcntl40`, `file_attr04`, `futex_waitv01` to `03`, `futimesat01`, `ioctl10`, `ioctl_ns02` to `04`, `ioctl_pidfd01`, `listmount04`, `lseek11`, `lsm_list_modules01`, `mallinfo2_01`, `memfd_create04`, `prctl10`, `ptrace07`, `ptrace09`, `ptrace10`, `sendfile09`, `signal06` |
| Gives a raw call a 32-bit structure; every time and limit here has 64 bits | `clock_nanosleep04`, `futex_wait_bitset01`, `getrlimit03`, `ppoll01`, `select04`, `setitimer01`, `timer_settime03`, `timerfd01` |
| Expects glibc's headers or answers, or a page of 4 KiB (`getpagesize` answers 64 KiB) | `epoll_wait06`, `gethostbyname_r01`, `nftw`, `nftw64`, `pipe2_04`, `remap_file_pages01`, `timer_create03` |
| Calls a function through a pointer of another type (`ORIVON_CALL_CASTS=1` runs such programs) | `prctl08` |
| A System V limit is lower | `shmctl03` |
| A signal to one thread also wakes others asleep on the same futex word, which Linux allows | `tgkill01` |

**The other folders (`../suites/ltp-more.list`): 59 of the 79 programs that pass on the Linux measured on pass in a tab** (69 do
not there). Files 20 of 29 (`fs`), direct and synchronous I/O 7 of 9 (`io`), memory 11 of 17 (`mem`), scheduling 3 of 4 (`sched`),
terminals 11 of 11 (`pty`), IPv6 1 of 3 (`lib6`), arithmetic 5 of 5 (`math`), the one `utsname` program that passes on Linux.

| Cause | Tests |
|---|---|
| Time limit: tens of thousands of file calls (Node ends `ftest01` in 41 seconds) | `ftest01`, `03`, `04`, `05`, `07`, `08`, `inode02`, `fsx-linux#small`, `dio_append`, `in6_02` |
| `O_DIRECT` asks for no alignment here | `diotest4` |
| No page protection; `MAP_FIXED` over memory the program took with `sbrk` or `malloc` answers `ENOMEM`; a private mapping is a copy | `mmapstress02` to `05` |
| The test is for x86 | `mmapstress08` |
| Needs `/proc` maps of the addresses it made | `vma01` |
| More than 64 programs at once | `hackbench` |
| A raw socket is refused with `EPERM`, as to any ordinary user (the machine measured on has no IPv6 and skips) | `asapi_01` |
| The test's own assumption that a function pointer is at least 4096; a WebAssembly one is a table index | `fsstress` |

`fsstress` with that line removed, `getpagesize` and `st_blksize` set to 4096 and one random generator on both sides prints the same
result for every operation in a tab as on Linux: seeds 2 to 8, 800 operations each, and seed 1, 500 (no `mknod`, no direct I/O).
Not run: the float tests, `rwtest`, `linktest.sh`, `sched_stress`, the realtime tests and what needs root or a shell script.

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
