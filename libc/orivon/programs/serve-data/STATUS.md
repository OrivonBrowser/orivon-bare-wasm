# Databases, brokers and cryptography, unpatched

`<name>.sh linux|wasm|test-linux|test-host` in this folder builds and tests one. No source is patched; the flags below are
what a developer adds.

| name | state | what a developer sees |
|---|---|---|
| LMDB 0.9.33 | full | Its five test programs and tools pass, 20 of 20 steps, as on Linux. |
| LevelDB 1.23 | full | Its test programs pass, db_test 57 of 57 among them (Linux fails one of those). Tests need `-fno-exceptions`. |
| SQLite 3.50.4 | different | 1209 of 1210 veryquick files pass (Linux 1210); one bounds a statement's time. WAL and mmap need `__wasi__` hidden from it. |
| OpenSSL 3.5.2 | different | TLS server and client work; 17 of 17 test programs tried pass. `make run_tests` not run. No AF_ALG engine, no loadable modules. |
| mosquitto 2.0.22 | different | Broker, publish and subscribe work, TLS among them. No plugins; its suite is not yet run. Needs `-include netdb.h`, `UNAME=WASI`. |
| HAProxy 2.8.5 | different | Proxies with health checks and master-worker. Needs ORIVON_CALL_CASTS=1. Its suite hands listeners from a native process, which cannot reach here. |
| memcached 1.6.39 | builds | Stores, reads and counts over TCP. Suite partly run: 9 files pass, three have failing subtests (not yet looked at), testapp's server does not start in time. |
| GnuTLS 3.8.3 | builds | Built with `--disable-cxx`; its suite is not yet run. |
| GnuPG 2.4.4 | full | Makes a key, signs, verifies, encrypts and decrypts with its agent. libgpg-error's lock objects are written by a run on the host. Its suite is not yet run. |

| library or host | state | what a developer sees |
|---|---|---|
| `sys/param.h` | full | Gives `NULL`, as glibc's does. |
| `malloc_trim` | full | A program may define its own. |
| A file removed while open, another made under its name | full | It has its own inode number and its own locks, as on Linux. |
| A read of many megabytes | full | A regular file's read is answered whole. |
| A connect that does not wait, to a closed port | full | `poll`, `epoll`, `SO_ERROR` and `send` say refused. |
