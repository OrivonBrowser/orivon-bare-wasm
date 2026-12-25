# Fresh programs: developer tools

Each program's release source, unpatched, built with the kit (`orivon-configure`, `orivon-cc`) and then used on the host.

| Program | Version | Result | What it took beyond `./configure && make` |
|---|---|---|---|
| GNU ed | 1.22.4 | runs | `CC=orivon-cc` to its configure, which is not autoconf's |
| GNU units | 2.26 | runs | nothing |
| pv | 1.10.5 | runs (a standard input of megabytes, after a host fix) | nothing |
| GNU indent, astyle | 2.2.13, 3.6.12 | runs | astyle: `make CXX=orivon-c++` |
| universal-ctags | 6.2.1 | runs | `./autogen.sh` |
| entr | 5.7 | runs (files changed, Ctrl-C) | `CC=orivon-cc` to make |
| wireguard-tools (`wg genkey`, `pubkey`) | master | runs | `make CC=orivon-cc PLATFORM=linux WITH_WGQUICK=no` |
| socat | 1.8.1.1 | runs (a server with three clients, Ctrl-C) | nothing |
| OpenSSL | 3.5.5 | runs | `no-shared no-module` |
| OpenVPN | 2.7.0 | runs (a client and a server over loopback with TLS, `--dev null`) | libcap-ng built first |
| libcap-ng | 0.8.5 | builds | `./autogen.sh` |
| GnuPG with gpg-agent and pinentry-tty | 2.4.8, 1.3.2 | runs (key, encrypt, sign, decrypt, verify); `wasix-run` waits while the agent lives | its libraries first; `orivon-configure` answering `objdump` (mended) |
| dialog, on ncurses 6.6 | 1.3 | runs (an input box, driven by Expect) once the terminfo files are among the site's own | ncurses: `--disable-stripping`; it needs terminfo files or `--with-fallbacks` |
| lftp | 4.9.3 | runs (get, cat, mirror from an HTTP server) | readline, zlib, OpenSSL first; a libtool run path (mended) |
| inotify-tools | 4.25.9.0 | runs | `./autogen.sh` |
| Fossil, with its server | 2.26 | runs (commit, four clients at once) | `--with-openssl` |
| CVS | 1.12.13 | runs (init, import, commit, log) | nothing |
| Expect, on Tcl 8.6.17 | 5.45.4 | runs (spawn, patterns, Ctrl-C) | `ORIVON_CHECKS=run`; `-Wno-implicit-int ...` (old C); its static build needs `-UUSE_TCL_STUBS` and `-lz`, as on Linux |
| GNU make, m4, grep, diffutils, dash, coreutils, xxd | newest | runs | make: an empty `doc/` the packaged source lacks |
| gawk | 5.3.2 | builds the program; `make` then runs it | a cross build's limit |
| GNU parallel, ack | 20240222, 3.8.1 | runs on Perl | ack: `File::Next` beside it |
| autoconf, automake, inside the host | 2.72, 1.18.1 | runs: their own `./configure && make && make install`, then `autoreconf -i` on a project | `--build=wasm32-unknown-linux-musl` (their `config.guess` predates the machine) |
| GNU hello, zlib: `./configure && make` inside the host, a stand-in compiler | 2.10, 1.3.1 | runs (290 checks) | the same `--build` |
| Ninja, cscope, Tcl | 1.13.2, 15.9, 8.6.17 | runs | cscope: a `libncurses.a` link to the wide ncurses, as distributions have |
| Subversion, with svnserve | 1.14.5 | runs (svnadmin, import, commit, checkout and commit over `svn://`); `wasix-run` waits while the server lives | APR, APR-util, expat and SQLite first, the first two with `ORIVON_CHECKS=run` |
| SQLite (as Subversion's library) | 3.46.1 | builds | `-DSQLITE_MAX_MMAP_SIZE=0`: it takes `__wasi__` for a system without mmap and leaves `sys/mman.h` out, then `__linux__` asks for mmap |
| bc | 1.07.1 | does not build: its make runs the `fbc` it has just built | a cross build's limit |
| CMake, ZNC | 4.2.3, 1.10.1 | does not build: `cannot use 'throw' with exceptions disabled` | they need `fork` and C++ exceptions, which no build has together |
| stress-ng | 0.20.01 | does not build: computed gotos, which the compiler for this target lacks | their probe passes, so it is not switched off |
| ncat (nmap) | 7.98 | does not build: `pcap.h` not found | the packaged source lacks its libpcap |
| BitlBee | 3.6 | does not build: needs GLib | not tried further |

Not tried: Meson, Mercurial (both need CPython built first), fish, hexyl (Rust), iperf2 (the packaged source lacks a file of its own),
rtorrent, pass.
