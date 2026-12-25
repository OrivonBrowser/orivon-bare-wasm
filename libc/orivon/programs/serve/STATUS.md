# Real programs without a patch: servers and network programs

`<name>.sh` in this folder builds and tests one. "Built" is not "works": the event libraries have had their tests run on the host.

| name | state | what a developer sees |
|---|---|---|
| zlib 1.3.1, c-ares 1.34.5 | full | Both build unpatched; zlib passes its own test, c-ares 600 of the 603 that pass on Linux. |
| libevent 2.1.12 | full | Builds unpatched; all tests that pass on Linux pass, its zlib filter test with `ORIVON_CALL_CASTS=1`. |
| libuv 1.51.0 | different | Builds unpatched; no urgent data or multicast, and a few file and terminal details differ. |
| SQLite 3.50.4 | different | Builds unpatched as for Linux, with posix locks, mmap and WAL; a program it starts needs the path the host knows. |
| OpenSSL 3.5.2 (with `no-pic`), Tcl 8.6.16 | open | Both build and others link them; their own tests are not run. |
| Redis 7.4.1 | different | Server and tools build unpatched; rebinding a port fails while its accepted connections are open. |
| nginx 1.30.4 | full | Builds unpatched with PCRE2, zlib and OpenSSL, serves and proxies; its test suite is only partly run here. |
| asio 1.36.0 | open | Its unit tests are built and run by `asio.sh`; no count yet. |
| mosquitto 2.0.22 | full | Broker and clients build unpatched without plugins; 118 of the 129 broker tests that pass on Linux pass. |
| memcached 1.6.39 | open | Builds unpatched; its suite passes on Linux, and its host run stops where testapp starts the server. |
| HAProxy 3.2 | differs | Builds unpatched and serves HTTP; start it with `ORIVON_CALL_CASTS=1`, as it calls functions through pointers of other types. |
| BusyBox 1.36.1 | works | Default configuration (without `tc`, as on Linux) builds unpatched; 878 of the 895 tests of its suite that pass on Linux pass here. |
| util-linux 2.40.2 | builds | All default programs build unpatched, static, with `-D__linux__`; `lsblk`, `lsmem`, `lscpu`, `lslocks` run. |
| procps-ng 4.0.4 | works | `ps`, `top`, `free`, `pgrep`, `pkill`, `pidwait`, `watch` and the rest build unpatched and print 37 of 37 facts Linux prints. |
| util-linux's own tests | checked | 58 of the 73 that need no root and pass on Linux pass here; 9 skip, `lslocks` cannot name holders, `waitpid` and `pipesz` differ. |
| PostgreSQL 17 | works | Unpatched, forkpic, real modules; 215 of 218 regression tests pass; tests that recurse thousands of calls deep are left out. |
| rebinding a port whose accepted connections are open | needs orivon | `bind` or `listen` answers `EADDRINUSE` until they close: `orivon.net` closes a listener's connections with it. |

curl, wget, OpenSSH, rsync, socat, dnsmasq, iperf3 and BusyBox httpd are in `../serve-net/`.
| util-linux 2.40.2 | builds | All default programs build unpatched, static, with `-D__linux__`; `lsblk`, `lsmem`, `lscpu`, `lslocks` lack files under `/sys` or `/proc`. |
| util-linux's own tests | checked | 58 of the 73 that need no root and pass on Linux pass here; 9 skip, `lslocks` cannot name holders, `waitpid` and `pipesz` differ. |
| memcached, wget | open | Not yet built. |
