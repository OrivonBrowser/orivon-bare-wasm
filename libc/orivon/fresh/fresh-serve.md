# Servers nobody had tried, built as they come

Newest releases, unpatched, built with this library and used. `--host=wasm32-wasi` (or the makefile's `CC=wasixcc`), the build with fork unless said.

| program | version | state | what it took beyond configure and make |
|---|---|---|---|
| LMDB | 0.9.33 | runs | `make liblmdb.a mtest mdb_*`: the `.so` target has no build with fork or without position-independent code |
| Valkey | 9.0.1 | runs | `MALLOC=libc` (jemalloc runs test programs while configuring), `OPTIMIZATION=-O3` (the compiler's `--version` does not say clang), `-D__linux__` |
| Unbound | 1.24.2 | runs | nothing |
| Dropbear (server, dbclient, dropbearkey) | 2025.89 | runs | nothing |
| ZeroMQ | 4.3.5 | runs | `--disable-shared`, `--host=wasm32-linux` (its `config.sub` predates wasi), build with exceptions |
| nanomsg | 1.2.2 | runs | nothing; its 28 test programs pass (`term` once failed on a loaded computer: a thread took over 100 ms to start) |
| HAProxy | 3.3.0 | runs, but: needs `ORIVON_CALL_CASTS=1` (it calls through pointers of other types) | `TARGET=linux-musl`, `-D__linux__` |
| Mosquitto, with TLS | 2.0.22 | runs | `WITH_SHARED_LIBRARIES=no WITH_PLUGINS=no`, built folder by folder: a plugin is a `.so`, which the build with fork does not have |
| vsftpd | 3.0.5 | runs | nothing; its own `run_as_launching_user` and `seccomp_sandbox=NO` as for any user who is not root |
| ProFTPD | 1.3.9 | runs | nothing |
| stunnel | 5.74 | runs | nothing |
| BIND 9 (named, dig) | 9.20.16 | does not build: `Cannot build: unrecognized architecture, see <urcu/arch.h>` (its liburcu has no port to WebAssembly) | not ours |
| coturn | 4.7.0 | runs | nothing; 80 of 80 messages relayed |
| Apache httpd (event), APR, APR-util | 2.4.66 | runs, but: a CGI script under `mod_cgid` answers 500 (200 of 200 pages, TLS and a 3 MB file are right) | cross-compiling answers (`ac_cv_*`, `apr_cv_*`) for checks that run a program, and `gen_test_char` built for the building computer |
| Berkeley DB | 18.1.40 | runs (transactions, a shared environment in two processes) | `--host=wasm32-linux` (old `config.sub`), `--disable-shared` |
| LevelDB | 1.23 | runs (4 threads, compaction, reopen); its own tests were not built: Google Benchmark has no WebAssembly clock | build with exceptions |
| chrony (chronyd, chronyc), not setting the clock | 4.8 | runs: answers NTP, `chronyc tracking` over its command socket, `^C` | `./configure --host-system=Linux --without-editline` |

Each was tried for minutes on one computer; only LMDB, nanomsg and Valkey ran a test or benchmark of their own.

## Not built, and why

| program | first obstacle | whose |
|---|---|---|
| Squid 7.3 | `cannot use 'throw' with exceptions disabled` in the build with fork: C++ cannot have both exceptions and `fork` | ours, open |
| lighttpd 1.4.82 | static assertion `POLLPRI == FDEVENT_PRI`: `<poll.h>` numbers the events as WASI does, not as Linux | ours, open |
| Postfix 3.11.7 | compiles with `-DNO_NIS` and Berkeley DB; the build was not finished. Its master needs root, as on Linux | not finished |
| OpenSMTPD 7.9.0 | `duplicate symbol: tls_free` between its libtls and the static `libssl.a` | OpenSSL built static |
| Dovecot 2.4.2 | `configure: cannot run test program while cross compiling` | Dovecot |
| MariaDB, RocksDB, Varnish, Tor, gRPC | not tried (Varnish compiles its configuration with a C compiler while it runs) | |
| BIND 9.20.16 | `Cannot build: unrecognized architecture, see <urcu/arch.h>` | liburcu |

## Faults these programs showed, all mended

A file mapped shared did not show later writes (LMDB). Configure's checks of a program's own libraries gave modules that do not load (Dropbear, lighttpd).
`0.0.0.0` and an IPv6-only `::` could not share a port (Valkey). The carried `sh` died at `^C` (Dropbear sessions). `__common__` crashed the compiler (Valkey).
`__builtin_return_address` stopped the build (HAProxy). `-pie`, `--dynamic-list`, `.lo` objects and `-fno-exceptions` links were refused (vsftpd, Mosquitto, LMDB, LevelDB).
`LINE_MAX` was missing (OpenSMTPD). `get_entry` clashed with the library (HAProxy). `SOL_TLS`, `<linux/netfilter_ipv4.h>`, `<linux/tls.h>`, `F_SETOWN`, `WTMPX_FILE` and `struct stat` from `<fcntl.h>` were missing.
