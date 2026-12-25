# GLib and what stands on it

Built from the pinned release of each recipe with no patch of its own, and run by its own tests here and on Linux.

| program | state | what a developer reads |
|---|---|---|
| libffi (our `-lffi`) | full | Its suite passes but for three tests that call a closure through a pointer of another type. |
| GMP 6.3 | different | Three of its tests call through a pointer of another type: started with ORIVON_CALL_CASTS=1 all pass. |
| libxml2 2.13 | full | Builds with meson; its own tests pass. |
| Cairo 1.18 | full | Image surfaces draw as on Linux: its test suite gives the same results, test by test. |
| D-Bus 1.14 | full | The daemon runs as a user over a Unix socket, with its clients in the same family of processes; 15 of its 16 test programs pass. |
| D-Bus, a policy naming a system group such as `bin` | different | The configuration is refused: only root, nobody's group and the user are known. |
| ICU 76 | full | Its three test programs pass. |
| D-Bus, a daemon and a client started separately | needs orivon | Each run has sockets of its own, so a client reaches a daemon only when both come from one program. |
| GLib 2.82 | different | Start with ORIVON_CALL_CASTS=1. 338 of 364 of its tests pass (6 skipped); Linux passes all but one of its own. |
| GLib, modules loaded at run time in a program that forks | limit | A program built for fork() cannot load shared libraries, so `g_module_open` of one fails. |
| building with meson | limit | Link with `-O1` or more: a fork build linked with no level makes the engine use gigabytes on large functions. |

## Elsewhere in the library

| name | state | what a developer reads |
|---|---|---|
| `errno` in C++98 and C++03 | full | `<errno.h>` compiles with `-std=c++98`. |
| `syscall(SYS_futex_time64, ...)` | full | The same as `SYS_futex`: times are 64-bit. |
| descriptors of the start folders | different | Numbers 3 to 5 are taken, so the first file opens as 6. They say close-on-exec and `close` leaves them. |
| `getgrnam`, `getpwnam` of system accounts | different | Only root, nobody's group and the user are known: a configuration naming `bin` or `daemon` is refused. |
| `execv`, `execl` | full | The new program gets the environment the caller has then, `setenv`'s changes included. |
| file names that are not UTF-8 | different | A file cannot be made with one: `EILSEQ`, where Linux takes any bytes. |
| `getaddrinfo` of an address with a zone, such as `fe80::1%lo` | different | Not resolved: the name is not found. |
| an IPv6 listener reached over IPv4 | different | The accepted socket says it is IPv4, where Linux says IPv6 with the address mapped. |
| starting threads and new programs | different | A thread takes some milliseconds and about 100 MB is used per running process: the work is done, later. |
