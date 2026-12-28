| Name | State | What a program sees |
|---|---|---|
| nanosleep, clock_nanosleep, sleep, usleep | full | A handler cuts the sleep short with EINTR and the time left. An ignored or blocked signal does not. |
| pause, sigsuspend, sigpause | full | Return EINTR once a handler has run. |
| select, pselect, poll | full | A handler ends the wait with EINTR; pselect's mask holds while it waits. |
| read, write and other waiting calls, SA_RESTART, siginterrupt | full | A handler without SA_RESTART ends the call with EINTR; with it the call goes on. |
| sem_wait, sem_timedwait | full | A handler without SA_RESTART ends the wait with EINTR. |
| sigqueue, rt_sigqueueinfo, real-time signals, SIGRTMIN, SIGRTMAX | different | Each queued signal runs its handler once, in order, with its value, also in a storm. At most 1024 wait at once. |
| siginfo_t, SA_SIGINFO | different | si_code, si_value, sender and child status are set. |
| sigwait, sigwaitinfo, sigtimedwait, sigpending | full | As on Linux, also from a thread that takes the whole process's blocked signals. |
| Signal masks across fork, exec, posix_spawn and pthread_create | full | Kept as on Linux. |
| Order of several signals unblocked at once | different | Handlers run lowest number first; Linux runs the highest first when sa_mask lets them nest. |
| SA_NODEFER, SA_RESETHAND, SA_NOMASK, SA_ONESHOT | full | As on Linux. |
| SA_NOCLDWAIT, SIGCHLD ignored | full | Children are reaped at once and wait answers ECHILD. |
| sigaltstack, SA_ONSTACK | full | The handler runs on the given stack. |
| sigsetjmp, siglongjmp | full | Leave a handler and restore the mask. |
| A handler that sets the mask, such as a SIGCHLD handler that blocks and restores | full | Its own signal is delivered again afterwards. |
| sigprocmask in a vfork child | full | The child's own: the parent keeps its mask and its pending signals. |
| A blocked signal that arrives during exec | full | Stays pending for the new program. |
| Signals pending beside one whose handler leaves by siglongjmp | full | Their handlers still run. |
| timer_create, timer_settime, timer_gettime, timer_getoverrun, timer_delete | different | As on Linux. A thread that only computes takes it at its next loop (ORIVON_PREEMPT=0 refuses that). |
| alarm, ualarm, setitimer, getitimer | different | Kept across exec, dropped by fork. CPU-time timers count elapsed time. A computing thread is interrupted at its next loop, also outside a terminal. |
| CLOCK_BOOTTIME, MONOTONIC_RAW, MONOTONIC_COARSE, REALTIME_COARSE, TAI, ALARM clocks | full | Read as on Linux; sleeping on an ALARM clock answers EPERM, as for an ordinary user. |
| clock_getcpuclockid, pthread_getcpuclockid | different | Read the caller's own program, also when another thread or process is asked. |
| pthread_cancel, cancellation points, cleanup handlers, thread destructors | full | A waiting thread ends with PTHREAD_CANCELED. |
| Asynchronous cancellation type | different | Acts in lock waits and system calls; in a terminal, with a timer linked, or with ORIVON_PREEMPT=1 also in a computing thread. |
| pthread_condattr_getclock | full | As on Linux. |
| pthread_mutexattr_setrobust, EOWNERDEAD | full | A mutex held by an ended thread reports EOWNERDEAD. |
| pthread_mutexattr_setprioceiling, setprotocol | different | Accepted with no effect: the browser schedules threads. |
| pthread_getschedparam, setschedparam, attr getschedparam/getschedpolicy | different | One policy, SCHED_OTHER; real-time policies answer EPERM, as for an ordinary user. |
| pthread_sigqueue, pthread_kill, tgkill | full | As on Linux. |
| Handlers for SIGSEGV, SIGBUS, SIGFPE, SIGILL | different | Run once on a trap, then the program ends. No siglongjmp: the trap has unwound the frames. si_addr is 0. |
| abort by trap (unreachable, __builtin_trap) | different | Ends by SIGABRT, or runs a SIGILL handler and ends by SIGILL where one is set. |
| Reading a null pointer | different | Gives a value. With ORIVON_NULL_CHECKS=1, below 1024 is SIGSEGV and siglongjmp works; libraries loaded later are unchecked. |
| A handler or thread function declared with empty parentheses, such as void handler() | different | Calling it traps: WebAssembly checks the parameters. Declare void handler(int). |
| A signal to a thread that only computes (^C, alarm, pthread_kill, pthread_cancel, spin locks) | different | Delivered at the next loop in a terminal, with a timer linked or ORIVON_PREEMPT=1 (0 refuses); else at a system call. Costs compute-heavy programs 0 to 7%. |
| Signals in a rewritten program inside recursion that has no loop | full | Taken at function entry. Such recursion runs about 1.4 times slower. |
| Signals in a rewritten program during a loop that only counts, such as a copy | different | Delivered when the counted loop ends. |
| A handled signal whose default ends a program, sent with kill() to a thread that takes none for 3 seconds (a long counted loop or a long library call) | different | The program is ended by it, so that kill always ends. Its own timers' signals never do. |
| fork, vfork, setjmp in a handler that interrupted a computing loop (build with fork) | different | They answer ENOTSUP there. siglongjmp out of the handler works. |
| Loops in libraries loaded with dlopen | limit | They do not take signals; the program's own loops and system calls do. |
| A timer armed only by a library loaded with dlopen | limit | The program is not rewritten for it, so a computing loop takes it at its next system call, unless ORIVON_PREEMPT=1. |
| clock, CLOCK_PROCESS_CPUTIME_ID, CLOCK_THREAD_CPUTIME_ID, getrusage, times | different | Count time on the engine less time blocked. Time the engine or the machine was busy elsewhere counts too. |
| Stop signals (SIGSTOP, SIGTSTP, SIGCONT) | open | Not part of this area: a stop signal still ends the program. |
| A signal pending in a `vfork` child at `exec` | full | A caught one runs its handler in the child first, as on Linux; the new program is not ended by it. |
| ucontext given to a handler | different | Not null: it holds the mask to go back to and the alternate stack, and no registers. |
| A signal to a forked child that waits and has made no call yet | full | Taken once the child is seen waiting, or at its first call. |
| A built program on a host older than its library | full | Starts and runs; a thread that only computes then takes its signals at its next system call. |
| `SIG_ERR` | full | It is -1, as on Linux. `SIG_IGN` is still a function, since 1 is a valid one here. |
| Core bit in a wait status (`WCOREDUMP`, `CLD_DUMPED`) | different | Set as Linux sets it where `RLIMIT_CORE` is over 0; no core file is written. |
| `RLIMIT_SIGPENDING` | full | A real-time signal past the limit of a blocked queue is refused with `EAGAIN`. |
| `syscall(SYS_futex, FUTEX_WAIT)` a signal arrives in | full | A handler without `SA_RESTART` ends the wait with `EINTR`. |
| Other threads asleep on the same futex word when one is signalled | different | They may wake and answer 0, which Linux allows any futex wait to do; a loop on the value goes on. |

## What the checks cost

Processor seconds of a whole run on a busy 4-core machine, best of five, with `ORIVON_PREEMPT` 0 and 1. A program that links no timer and runs outside a terminal pays nothing; one that links a timer pays this also when it never arms one (PHP, CPython and Perl link one).

| Program | off | on | on the run alone |
|---|---|---|---|
| A tight loop in C | 1.55 | 1.55 | 0% |
| Lua 5.4, fannkuch | 4.28 | 4.68 | +9% |
| PHP 8.4, `bench.php` | 4.63 | 5.23 | +3%, and 0.5 s more to start |
| CPython 3.13, nbody, fannkuch, richards | 7.35 | 8.35 | +12%, and 0.5 s more to start |

The check cannot be added when a timer is first armed: a running module cannot be rewritten.
