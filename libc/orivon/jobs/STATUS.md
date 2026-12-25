# Processes, sessions, stopping, limits

| Name | State | What a program sees |
|---|---|---|
| `setsid`, `getsid`, `setpgid`, `getpgid`, `getpgrp`, `setpgrp` | full | As on Linux, with its errnos; the group and session of the page that started the program are its own number. |
| `kill`, `killpg` of a group | full | As on Linux, within the programs this one started. |
| `kill(-1)` | different | Reaches the programs this one started; with none but itself it answers ESRCH. |
| orphaned process groups | full | A stopped orphaned group gets SIGHUP and SIGCONT; terminal stop signals do not stop it. |
| `daemon` | different | The daemon runs on after the first program ends; the program counts as running until the daemon ends. Build with fork. |
| `posix_spawnattr_setpgroup`, `POSIX_SPAWN_SETSID`, `POSIX_SPAWN_SETSIGMASK` | full | The child starts in that group or session, with that mask. |
| `posix_spawnattr_setschedparam`, `setschedpolicy` | different | Kept and given back; the child is scheduled no differently. |
| SIGSTOP, SIGTSTP, SIGTTIN, SIGTTOU, SIGCONT | different | As on Linux, but a thread that only computes stops at its next system call. |
| `waitpid`, `wait3`, `wait4`, `waitid` | full | Exit, signal, stop, continue, `WNOWAIT`, `P_PGID`, `P_PIDFD`, `SA_NOCLDSTOP` and `SA_RESTART` as on Linux. |
| `tcgetpgrp`, `tcsetpgrp`, `tcgetsid`, `TIOCSCTTY`, `TIOCNOTTY` | full | For a program shown in a terminal; without one they answer ENOTTY. |
| Ctrl-C, Ctrl-Z, Ctrl-\ and background reads | full | They reach the group in front; reading from behind stops with SIGTTIN. |
| `/dev/tty` | full | The controlling terminal; without one every open answers `ENXIO`. |
| `prctl` name, parent death signal, subreaper, dumpable, no new privileges | full | As on Linux. |
| `prctl(PR_SET_SECCOMP)` | different | EINVAL, as on a Linux built without seccomp. |
| `prlimit`, `getrlimit`, `setrlimit` | full | Kept by each process, passed to children and across `exec`; raising a ceiling is EPERM, as for an ordinary user. |
| `RLIMIT_NOFILE`, `RLIMIT_FSIZE`, `RLIMIT_CPU` | different | They act. The starting folders hold descriptor numbers, so a low limit leaves fewer; SIGXCPU comes at the next call. |
| `RLIMIT_AS`, `RLIMIT_DATA` | different | Past the limit `malloc`, `mmap`, `sbrk` and new threads fail as on Linux; one set from another process is not seen. |
| `RLIMIT_NPROC`, `RLIMIT_STACK` | limit | Kept and answered, not enforced; a program may have at most 64 processes. |
| `getrusage`, `times` | different | Time between system calls, as user time; memory size; no page faults or context switches. |
| `getpriority`, `setpriority`, `nice` | full | Kept and read back; an ordinary user cannot raise priority. Nothing is scheduled by them. |
| `sched_getscheduler`, `sched_setscheduler`, `sched_getparam`, `sched_setparam`, `pthread_getschedparam`, `pthread_setschedparam` | full | Ordinary policies are kept; real-time ones answer EPERM. |
| `sched_get_priority_max`, `sched_get_priority_min`, `sched_rr_get_interval`, `sched_yield` | full | Linux's figures. |
| `sched_getaffinity`, `sched_setaffinity`, `pthread_*affinity_np`, `sched_getcpu` | different | The processors the page reports; the choice is kept, and threads run where the browser puts them. |
| `pthread_setname_np`, `pthread_getname_np`, `gettid` | full | As on Linux. |
| `ioprio_get`, `ioprio_set` | different | Set, refused and read back as on Linux, a group's too; nothing is scheduled by them. |
| `pidfd_open`, `pidfd_send_signal`, `pidfd_getfd`, `poll` of a pidfd | full | For the programs this one started. |
| `syscall` | full | Each number calls the library's function or the host, with Linux's errno; a number nothing has is ENOSYS. |
| `syscall` 64-bit arguments | different | An offset is one 64-bit argument, as on 64-bit Linux; `preadv` and `pwritev` take two words. |
| `syscall(SYS_io_uring_setup)`, `SYS_clone3`, `SYS_rseq`, `SYS_io_setup` | different | ENOSYS, as on a kernel without them; programs take their older path. |
| `syscall(SYS_openat2)` | different | Opens as `openat`; any `resolve` flag is ENOSYS, so a program bounds the walk itself. |
| `syscall(SYS_futex)` wait, wake, `wake_op`, private and shared, time limits | full | As on Linux, on the queue the library's own locks sleep on. |
| `FUTEX_REQUEUE`, `FUTEX_CMP_REQUEUE`, wake with a bitset | different | Waiters are woken, not moved or matched; each looks again, so a later wake on the second word finds none. |
| `syscall(SYS_futex)` and signals | different | A handled signal ends a wait with 0, as a spurious wake, not EINTR. |
| `FUTEX_LOCK_PI`, `TRYLOCK_PI`, `UNLOCK_PI` | different | The lock works; no priority is inherited. `WAIT_REQUEUE_PI` is ENOSYS. |
| `syscall(SYS_getdents64)`, `syscall(SYS_statx)` | full | As on Linux. |
| `close_range`, `closefrom` | full | As on Linux. |
| `membarrier` | different | Offers no command, as a kernel may; a program that asks takes its own memory fences. |
| `clone` | limit | Forms that act as `fork` or `vfork`, with a function, in the build with fork; shared memory answers EINVAL, namespaces EPERM. |
| `ptrace`, `kcmp` | limit | ESRCH for a program that is not there, else EPERM, as where tracing is forbidden. |
| `process_vm_readv`, `process_vm_writev` | different | Copies within the calling program; another program's memory is EPERM. |
| `reboot`, `sethostname`, `setdomainname`, `vhangup`, `init_module`, `delete_module`, `klogctl`, `iopl`, `ioperm`, `settimeofday`, `stime` | full | EPERM, as Linux answers an ordinary user. |
| `adjtime`, `adjtimex`, `clock_adjtime` | full | Reading answers an unsynchronised clock; setting is EPERM. |
| `personality`, `unshare`, `setns` | full | As Linux answers an ordinary user; namespaces are EPERM. |
| `arch_prctl` | different | EINVAL: the processor is not x86. |
| `seccomp`, `bpf`, `landlock_*`, `rseq` | full | EINVAL, EPERM and ENOSYS, as an ordinary user sees on a Linux without them. |
| `pause` | full | As on Linux. |
| `system`, `popen` | limit | Need a `/bin/sh` the program can run; none comes with this part. |
| `pthread_rwlockattr_setkind_np`, `getkind_np` | full | The non-recursive writer preference holds new readers back while a writer waits, as under glibc. |
| `pthread_mutexattr_getprioceiling` | different | A ceiling from 1 to 99 is kept and read back; no thread has a priority, so it changes nothing. |
