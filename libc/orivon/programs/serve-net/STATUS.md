# Network programs, unpatched

`<name>.sh` builds one and tests it (`../serve/lib.sh` says how). All build with no patch of their own; `gaps/` stands in for what the
library lacks and is listed below. "Here" is the host in Node, "Linux" this computer.

| name | state | its tests or its use, here against Linux | what a user notices |
|---|---|---|---|
| curl 8.15.0 (OpenSSL 3.5.2, zlib) | full | cases 1 to 500: 458 of 458 as on Linux. | Nothing found. |
| wget 1.25.0 | different | testenv 46 of 48 (Linux 47), tests 58 of 88 (66), 22 skipped on both. | Recursive download stops in a CSS file (wget declares a function wrongly, which WebAssembly traps); `-N` cases see file times this computer set. |
| OpenSSH 10.0p1 | full | Client and server in use, 9 of 9 (Linux 8: its sandbox refuses a terminal). Its regression suite restarts daemons by signals from outside and was not run through. | A server started by the client logs to stderr. |
| rsync 3.4.1 | different | Its suite inside the guest: 30 pass, 3 fail, 10 skipped; daemon cases pass. | `-R` leaves a parent folder's time; itemize shows a new symlink's time column; hard-link case not explained. |
| iperf 3.19.1 | full | TCP, reverse, 4 streams, both ways, UDP: 5 of 5. | Nothing found. |
| dnsmasq 2.91 | full | Own names, hosts file, forwarding, cache, UDP and TCP: 8 of 8. DHCP needs root on Linux too. | Nothing found. |
| BusyBox 1.36.1 httpd | different | Static, ranges, auth, CGI, ETag, gzip, 12 at once: 13 of 13. | No IPv6 (`s6_addr32`). |
| socat 1.8.0.3 | limit | Linux: 287 ok, 4 failed, 302 not run. Here it stops at `assert(O_RDONLY==0)`. | Does not run: it computes with `O_RDONLY` 0, `O_WRONLY` 1, `O_RDWR` 2. |

## What `gaps/` and the recipes stand in for

- `linux/capability.h`; `RTMGRP_*`, `struct ndmsg`, `NUD_*`, `NDA_*`, `IFA_F_*`, `struct ifa_cacheinfo` in `linux/rtnetlink.h`.
- `struct in6_addr` has no `s6_addr32`; `fd_set` has no `fds_bits` (socat).
- `S_IFIFO` and `S_IFSOCK` are 0xc000 and 0xe000, not 010000 and 0140000.
- `-fPIC` is refused in a build with fork (OpenSSL: `no-pic`); `wasm-ld` refuses `--start-group`, `--end-group`, `--warn-common`.
- `wasixcc` puts `-lc` before the objects, so a `main` in an archive loses to the library's own wrapper (BusyBox).

## What differs beyond one program

| what | state | what a developer sees |
|---|---|---|
| `O_RDONLY`, `O_WRONLY`, `O_RDWR` | different | Bits of the library's own, not 0, 1, 2: a program that computes with them misbehaves. |
| Closing a listening socket with accepted connections open | different | The port stays taken until they close; `orivon.net` closes a listener's connections with it. |
| `toybox xargs` among the packaged programs | different | Reads no quotes or backslashes. |
| A function declared with another type than it has | limit | The call traps. |
| A shell's `ssh -f` under the Node runner | different | The runner returns only when every process has ended. |

## Needs orivon

`TcpServer.stopListening(): Promise<void>`: stops accepting and frees the port, leaving accepted connections open, as `close()` of a
listening socket does. Today the host keeps the `TcpServer` open until the last accepted connection closes, resetting new ones.
