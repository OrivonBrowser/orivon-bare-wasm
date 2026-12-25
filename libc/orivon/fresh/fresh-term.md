# Fresh terminal programs, unpatched

Each is the newest release's source, built with this library as its own instructions say, then used on the host. Built with
`--host=wasm32-wasi`, `CC=wasixcc`, in the build with `fork`, with `__linux__` and `__unix__` defined.

| program | version | result | beyond its own instructions |
|---|---|---|---|
| htop | 3.5.3 | runs: processes, meters and keys | `--host=wasm32-unknown-linux-musl`: with `wasm32-wasi` it picks its "unsupported" system |
| nnn | 5.3 | runs | `make CC=wasixcc` |
| nano | 9.3 | runs: edits and saves | nothing |
| screen | 5.0.1 | runs: windows, switching, ^C, the same screens as on Linux | `--disable-pam` (there is no PAM) |
| mutt | 2.5 | runs: opens a mailbox, reads, deletes, purges | `--disable-doc` |
| lynx | 2.9.3 | runs: shows a page and follows a link | `make install` for its `lynx.cfg` |
| ncdu | 1.22 | runs | nothing |
| calcurse | 4.9.1 | runs | nothing |
| fzy | 1.1 | runs, reading a list from a pipe | `make CC=wasixcc` |
| tig | 2.6.1 | runs with git 2.52: log, diff, keys | nothing |
| 7-Zip | 26.06 | runs: packs, tests and extracts with four threads, zip with a password | the build with exceptions (`WASIXCC_WASM_EXCEPTIONS=yes`), `makefile.gcc`; the clang makefile's `-Weverything -Werror` stops at a 32-bit sign warning |
| jq | 1.8.2 | runs, but `tojson` of a value nested more than about 6000 deep ends with SIGSEGV; with a 32 MB stack all 550 of its tests pass | the oniguruma submodule, which the tag archive leaves empty |
| lz4 | 1.11.1 | runs | `WASIXCC_PIC=yes`: it builds a shared library |
| brotli | 1.2.1 | runs, with its `.so` files in `/usr/local/lib` | `WASIXCC_PIC=yes`, for the same reason |
| xz | 5.8.5 | runs, files and pipes, four threads | nothing |
| zstd | 1.6.0 | runs, four threads, files and pipes | nothing |
| unrar-free | 0.3.3 | runs, the same output as on Linux | `LIBS="-llzma -lz"`; `ac_cv_func_realloc_0_nonnull=yes`, a guess autoconf makes in any cross build |
| p7zip | 17.06 | runs: packs and extracts | the build with exceptions; `make 7za` |
| GLib (library) | 2.90.0 | builds with gio, unpatched | a meson cross file; `pkg-config --static` for what links it |
| mc | 4.8.33 | runs with `ORIVON_CALL_CASTS=1`: panels, change folder, viewer. Without it it crashes on start | `--host=wasm32-unknown-linux-musl`, `ac_cv_search_stdscr=-lncurses`, `PKG_CONFIG="pkg-config --static"`, `LIBS=-lpcre2-8` |
| irssi | 1.4.5 | runs: connects, joins, sends; its 5 test programs pass | `ORIVON_CALL_CASTS=1` in its environment, or every GLib callback cast crashes it |
| aria2 | 1.37.0 | does not build: it is C++ that throws and calls `fork`, which no build has together; and it does not compile against OpenSSL 4 | |
| w3m | 0.5.3 | does not build: its collector, bdwgc 8.2.12, "has not been ported to this machine/OS combination" (WebAssembly without Emscripten) | |
| cmus | 2.13.1 | does not build in the build with fork: its plugins are shared libraries, and it has no audio device to play to | left |

Not tried: emacs (its build runs the program it has just built, and it has no cross build), neovim and weechat (no time:
several libraries each), newsboat and taskwarrior (Rust), transmission (the tag archive lacks its bundled libraries).

## Open

- The default stack is 8 MB, as on Linux, but a C frame here takes more of it: jq's deepest tests need about 16 MB
  (`-Wl,-z,stack-size=33554432`).
- A shared library fails to link in the build with `fork` alone ("PIC without wasm exceptions is not a valid build
  configuration"), so a program with one needs `WASIXCC_PIC=yes`, and then every library it links does.
- A configure that looks for a variable of a library (`stdscr`) declares it as a function, and the link says "symbol type
  mismatch": it needs the answer given (`ac_cv_search_stdscr`).
- A program built on GLib crashes at its first callback cast unless `ORIVON_CALL_CASTS=1` is in its environment.
- With `--host=wasm32-wasi` a program sees `__linux__` but its configure does not think it is on Linux: htop picks its
  "unsupported" system and mc fails to compile. `--host=wasm32-unknown-linux-musl` agrees with the headers.
- C++ that throws and calls `fork` has no build (aria2); ncurses' C++ binding needs `--without-cxx-binding` for the same.
- `pkg-config` does not find the sysroot's `libffi.pc` by itself.
