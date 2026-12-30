# Waiting for things

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| `inotify_init`, `inotify_init1`, `inotify_add_watch`, `inotify_rm_watch`, `sys/inotify.h` | full | Every change the program and its children make is told at once, with Linux's events, names, cookies and order. |
| inotify of changes made outside the program | different | A change by the page or another program of the app tells create, modify, close and delete; a move tells as delete and create. |
| inotify after `truncate` by path | different | Also tells an open and a close-after-writing. |
| inotify after `chmod`, `chown` | different | Tells nothing; `utime` and `touch` tell `IN_ATTRIB`. |
| `timerfd_create`, `timerfd_settime`, `timerfd_gettime`, `sys/timerfd.h` | full | The steady clocks and the time of day, absolute times, intervals and overrun counts, under `poll` and `epoll`. |
| `TFD_TIMER_CANCEL_ON_SET` | different | Accepted; setting the program's clock does not cancel the timer. |
| `signalfd`, `sys/signalfd.h` | different | A signal in the set goes to the descriptor even when not blocked; programs block it first, and see Linux's behaviour. |
| `ppoll`, `pselect`, `epoll_pwait`, `epoll_pwait2` | full | The signal mask holds for the wait, and a pending signal it lets through ends it with `EINTR`. |
| `<poll.h>` numbers (`POLLIN`, `POLLOUT`, `POLLHUP` and the rest) | full | Linux's numbers, at build time and in `revents`; objects built from other headers keep theirs. |
| `poll` asking for nothing, `POLLRDHUP`, `POLLNVAL`, negative descriptors | full | As Linux. |
| `select`, `pselect` third set, `POLLPRI` | full | Accepted and waited on; nothing here produces out-of-band data, so it is never ready. |
| `epoll_create`, `epoll_create1` | full | Size and flags are checked, and `EPOLL_CLOEXEC` holds. |
| `EPOLLIN`, `EPOLLOUT` and the rest beside `POLLIN`, `POLLOUT` | full | The same numbers, as on Linux, so what a program registers with one it reads with the other. |
| `epoll_wait` with room for more than 256 events | different | One call answers 256 at most; the rest come at the next, each in its turn. |
| `O_ASYNC`, `FIOASYNC`, `F_SETOWN`, `F_GETOWN`, `F_SETOWN_EX`, `F_GETOWN_EX`, `F_SETSIG`, `F_GETSIG`, `FIOSETOWN`, `SIOCSPGRP`, `SIOCGPGRP` | full | A signal is sent when a pipe or socket gets input or room; on a terminal it is not yet tested. |
| `FIONREAD`, `FIOCLEX`, `FIONCLEX` | full | As Linux; `FIONREAD` no longer waits. |
| `F_GETLEASE`, `F_SETLEASE` | different | Granted and refused as Linux does; the holder is signalled when another open breaks it, but that open is not delayed. |
| `F_NOTIFY` | full | A signal for the events asked of a folder, once or with `DN_MULTISHOT` each time. |
| `F_GET_RW_HINT`, `F_SET_RW_HINT` and the `FILE` pair | full | The hint is kept and answered. |
| `F_GETPIPE_SZ`, `F_SETPIPE_SZ` | full | The size is kept and honoured, rounded up to pages, at most 1 MiB; EINVAL past 2^31. |
| `fanotify_init`, `fanotify_mark`, `sys/fanotify.h` | full | `EPERM`, as Linux answers an ordinary user. |
| `eventfd` with `EFD_SEMAPHORE` | full | As Linux. |
| `userfaultfd`, `io_uring_setup`, `io_setup` | different | `ENOSYS`, as a kernel built without them; programs fall back. |
| `fd_set`, `fds_bits`, `NFDBITS`, `fd_mask` | full | A bitmap as on Linux, sized by the program if it likes; objects built with the earlier list layout still work. |
| `epoll_ctl` without an event | full | EFAULT, except for a removal. |
| inotify of a removed, open file | full | Its reads, writes and changes are still told, and its close and deletion in Linux's order. |
| a full pipe in `epoll` | different | Writable again once 4 KiB are free, as Linux with 4 KiB pages, though `getpagesize` says 64 KiB. |
