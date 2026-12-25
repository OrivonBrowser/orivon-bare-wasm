Terminals. `musl.txt` and `headers.txt` switch musl's on; `top/` has what musl lacks. The host side is the shim's
`kernel/pty/`, reached by `ioctl` (29). `tests/` holds what a program sees, beside Linux.

`programs/` builds real programs with this library and with this computer's compiler, and `programs/run.sh <script.keys>`
types into each through `forkpty` and compares every byte the screen got:

| Recipe | What it builds |
|---|---|
| `ncurses.sh` | ncurses 6.5 with its test programs and built-in terminal descriptions; run it first |
| `readline.sh` | GNU readline 8.3 and its examples |
| `less.sh`, `nano.sh`, `bash.sh` | less 668, nano 8.4, bash 5.3 |

| Script | Against Linux |
|---|---|
| `readline-edit`, `readline-resize`, `readline-complete`, `less`, `nano`, `bash`, `tput`, `infocmp`, `ncurses-firstlast`, `ncurses-menu` | The same bytes |
| `ncurses-view`, `ncurses-worm` | Run; a clock and random moves make the bytes differ from run to run |
| `readline-signals` | The library prints a line when a signal's default action ends a program |
| `bash-interrupt-read` | Ctrl-C does not end a blocked `read`: the host starts a `read` again after every handler |

What the programs needed that the library does not have yet, and the recipes stand in for: `sigsetjmp` in the build with `fork`
(`compat.h`), `mknod` (bash), `getlogin` and `getlogin_r` (`nologin.c`), `P_tmpdir` (`nano.h`), a three-argument `main`
(bash). `execv` hands on the environment the program started with, not `environ`, so `drive.c` uses `execve`.
