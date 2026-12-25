| name | state | what a developer reads |
|---|---|---|
| `posix_openpt`, `/dev/ptmx`, `/dev/pts/N` | full | Pseudo terminals work between the programs of one site, up to 256 at once. |
| `grantpt`, `unlockpt`, `ptsname`, `ptsname_r` | full | As on Linux. |
| `openpty`, `login_tty` | full | As on Linux. |
| `forkpty` | full | As on Linux, in the build with `fork`; the build with exceptions has neither. |
| `ttyname`, `ttyname_r` | full | The page's terminal is `/dev/pts/0`; new ones count up from it. |
| `ctermid`, `ttyslot` | full | `/dev/tty` and 0, as on Linux. |
| `getpass` | full | Reads from the controlling terminal without echo. |
| `tcgetattr`, `tcsetattr`, `struct termios` | full | Every flag and special character is kept; the line discipline acts on them. |
| `cfmakeraw`, `VMIN`, `VTIME` | full | As on Linux. |
| `TCGETA`, `TCSETA`, `struct termio` | full | The old requests answer too; a null pointer is `EFAULT`. |
| line editing, echo, `IXON`, `OPOST` | full | The same editing and echo as Linux, on the page's terminal and pseudo ones. |
| `tcflush`, `tcflow`, `tcdrain`, `tcsendbreak` | full | As on Linux; a pseudo terminal has nothing to drain and no line to break. |
| `TIOCGWINSZ`, `TIOCSWINSZ`, `tcgetwinsize` | full | A new size sends `SIGWINCH` to the programs of that terminal. |
| `TIOCPKT`, `TIOCGPTPEER`, `TIOCGPTN`, `TIOCSPTLCK` | full | As on Linux. |
| `TIOCEXCL`, `TIOCNXCL`, `TIOCGETD`, `TIOCSETD` | different | Only the one line discipline exists; an exclusive terminal refuses a further open. |
| `TIOCSTI`, `TIOCMGET`, `KDGKBTYPE` | full | Refused (`EIO`, `ENOTTY`), as Linux answers an ordinary user on a pseudo terminal. |
| `TIOCINQ`, `TIOCOUTQ`, `FIONREAD` | different | Output is taken as it is written, so `TIOCOUTQ` is always 0. |
| `tcgetsid`, `TIOCSCTTY`, `TIOCNOTTY` | different | A terminal's session is the site's one session. |
| `TIOCSPGRP`, `TIOCGPGRP`, `TOSTOP` | different | The group in front is kept and hears keyboard signals; no process is stopped yet, so `TOSTOP` does nothing. |
| `vhangup` | full | `EPERM`, as Linux answers an ordinary user. |
| `pty.h`, `utmp.h`, `sys/termios.h` | full | A program that includes one compiles. |
| `poll` on a hung-up terminal | different | A hung-up end reports `POLLIN` with `POLLHUP`; a read then answers the end or the error. |
