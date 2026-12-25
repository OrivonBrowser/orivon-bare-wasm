# Servers, second round: what the first ones showed, and the rest

Newest releases, unpatched, built with this library. The build with fork unless said.

| program | version | state | what it took beyond configure and make |
|---|---|---|---|
| Apache httpd (event, `mod_cgid`) | 2.4.66 | runs: CGI by GET and POST, 100 of 100 in turn and 100 of 100 four at a time | a compiler wrapper that runs what `configure` compiles (below), `gen_test_char` built for the building computer |
| Apache httpd (prefork, `mod_cgi`) | 2.4.66 | runs: the same CGI counts | the same |
| lighttpd, with CGI | 1.4.82 | runs: CGI 100 of 100 in turn and four at a time, a 3 MB file is right | `WASIXCC_PIC=yes` with fork (its modules are `.so` files), PCRE2 built the same way |
| LMDB, its own tests | 0.9.33 | runs: `mtest` 1 to 5 end with 0, as natively (`mtest6` does not compile on Linux either) | nothing for them |
| LevelDB, its own tests | 1.23 | runs, but: 29 of its 30 test programs pass; `env_posix_test` 6 of 7, as a scan of all descriptor numbers finds the one a mapped file keeps | C++ exceptions; GoogleTest's death tests ask for `fork`, so a `fork` that fails was linked in |
| Postfix (`postconf`, `postmap` with LMDB, `smtp-source` to `smtp-sink`, 200 messages over 8 sessions) | master branch | runs, but: `master` needs root, as on Linux; a test helper `.so` of its makefile does not build (`make -i`) | `-DNO_DB -DHAS_LMDB`, `default_database_type=lmdb` |
| OpenSMTPD | 7.8.0p0 | does not build: `duplicate symbol: tls_free` between its libtls and a static OpenSSL, as a static link does on Linux | |
| Dovecot | 2.4.2 | configure passes with the wrapper; does not build from the git source: it downloads Unicode tables from a host this computer cannot reach, and its plugins need shared libraries | not finished |
| BIND 9 | 9.20 | does not build: liburcu has no WebAssembly port | not ours |
| Squid | 7.3 | needs C++ exceptions with fork, which another change brings | not tried again |
| Tor, MariaDB, RocksDB, Varnish, gRPC | | not tried (Tor's source hosts were not reachable; Varnish compiles its configuration with a C compiler while it runs) | |

## Faults found and mended

- `<poll.h>` had WASI's numbers, and lighttpd asserts Linux's at build time.
- libtool names `-lc` when it links a shared library, which put a second C library with its own heap inside it: lighttpd's `mod_cgi.so` crashed under
  parallel requests, freeing what the program had allocated.
- A build with fork and `-shared` failed with a message naming nothing to set.
- `wasixcc --version` did not name clang on its first line (Valkey's makefile).
- A shared mapping held its file on the lowest free descriptor number, which a program then exec'd kept open.
- APR's and httpd's `configure` stopped on checks that run a program: `libc/kit/share/config.site` now answers them, each measured by
  `libc/kit/tests/config-site.c`. With it, APR's cross-compiled configuration headers are those measured by running its checks.

## Open

- `mmap(MAP_FIXED)` at the address a shared file mapping had, after `munmap`, fails with `EINVAL`; Linux maps there. Autoconf's `AC_FUNC_MMAP` therefore says
  `no` when run (Expat). Repro: map a file shared, unmap it, map another private and fixed at the same address.
- A file mapped shared keeps one descriptor of the program's (512 or above, closed at exec); Linux keeps none.
- A program that is killed leaves its socket files, and process numbers start again at 1 in the next run, so a server that names its socket by its
  number (Apache's `cgisock.2`) finds it taken.
- CGI that answered 500 under `mod_cgid` in an earlier round does not on this library.

## Configuring by running

A `configure` that is told it is not cross-compiling (`--build` the same as `--host`), with a compiler wrapper that turns each `conftest` program it links into
a script running it on the host, measured all of APR's checks and gave the same headers as the answers above. It does not reach programs a makefile builds and
runs itself (httpd's `gen_test_char`).
