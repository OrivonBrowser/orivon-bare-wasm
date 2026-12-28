# libc/orivon: what the C library gains beyond its patches

`libc/source.sh` links this folder into the library's source as `orivon/`. One folder an area:

| In `<area>/` | What it is |
|---|---|
| `musl.txt` | Files of musl's own `src/` to switch on, one a line, such as `linux/timerfd.c`. Their `syscall(SYS_x, ...)` goes to the host as `orivon_32v1.syscall`, by Linux's asm-generic number |
| `headers.txt` | musl's public headers to install, such as `sys/timerfd.h` |
| `include/` | New public headers, or ones that take the place of the library's |
| `top/*.c` | New sources that use musl's internals (`syscall.h`, `pthread_impl.h`) |
| `bottom/*.c` | New sources that call WASIX itself (`wasi/api.h`), and `orivon_syscall.h` |
| `tests/*.c`, `*.expected` | Programs that print what they see, and what Linux prints (`libc/test.sh`) |

`core/` holds what the others stand on: the numbers and the raw call. A file of the library that is already built and is wrong is changed in
`src/wasix-libc` and kept by `libc/patch.sh <number> "<subject>"` as a patch. Build with `libc/dev.sh`, test with `libc/test.sh <area>`.

## Programs already built

A published program is not built again when this library or the host changes. What keeps it running:

- A host call keeps its number, its signature and its structures: new ones are added, none is changed. The host goes on answering a number the library
  has left: a memory file held in the program's own memory is told by 10030 and 10031, and by 10025 and 10026 in programs linked before.
- The host is handed the numbers it always was (`O_*`, `F_*` commands, `SHUT_*`, `SOCK_*` flags, `<poll.h>`'s bits), whatever numbers the headers give a program. Where
  Linux's differ, the headers call a name of its own (`__orivon_open`) that translates; the plain symbol keeps the old numbers, and the plain `readdir` the earlier
  `struct dirent`, for objects built elsewhere. `dlsym()` answers the name the headers call.
- The exports the host reads (`__orivon_shared`, `__orivon_shared_later`, `__orivon_shared_always`) keep their names.

The host repository keeps programs built with earlier libraries and runs them (`src/shim/wasix/tests/built-before/`).
