# Programs tried as they come: interpreters and small compilers

Each program is its newest release, unpatched, built with this library as its own instructions say. A build that runs
what it has just built is given an emulator that runs it on the host.

| program | version | result | what it took beyond its own instructions |
|---|---|---|---|
| Duktape | 2.7.0 | runs | nothing |
| QuickJS | 2026-06-04 (master) | runs, tests closure, language, builtin, loop, bigint, cyclic_import, worker, std, rw_handler pass | `CROSS_PREFIX`, so that `qjsc` runs on the build machine |
| Janet | 1.43.1 | runs, its 33 suite files pass; a server with 5 clients, a child process with a pipe, `os/sigaction`, threads, a native module built with `-shared` | `RUN=<emulator>`; built with shared libraries and fork |
| MiniSat | 2.2 (master) | does not build: with clang, Linux or not, `SolverTypes.h:55: friend declaration specifying a default argument must be a definition` | zlib; it includes glibc's `<fpu_control.h>`, which the library now has |
| mruby | 4.1.1 | runs, its tests: 2628 of 2702 pass, 1 fails (`File.realpath` run from `/`, as on Linux there), the rest skip | a cross build of its own `build_config`; `MRB_INT64` and `MRB_NO_BOXING` for its rational tests on 32 bits. It takes the linker's `etext` and `edata`, which the library now has |
| Wren | 0.4.0 | runs, 862 of 862 tests (one needs more than 30 s on a loaded machine) | `config=release_32bit` (the default asks `-m64`) |
| Chibi Scheme | 0.12 | runs, R7RS 1225 of 1225; `(process-running? (parent-process-id))` was false (mended); about 9 s to start on a loaded machine | the emulator as the compiler's output; shared libraries and fork |
| PARI/GP | 2.17.4 | runs: `factor`, `system`, `extern`, `parapply`; the 58 test files that ran in 25 minutes pass | `./Configure --host=wasm32-linux` asks once because no X11 and no readline are found; static |
| GForth | 0.7.3 | runs (`gforth-ditc` with `gforth.fi`), but `1 0 /` ends it with SIGFPE where Linux throws "Division by zero", and its build stops at its own check: the first line a program prints to a pipe is flushed at once (musl), and the SIGFPE test | a newer `config.sub`; a native `gforth` to cross build |
| SQLite | 3.55.0 | builds only with `-U__wasi__`: else it takes `__wasi__` for classic WASI, leaves `mmap` out of its includes but not its code, and drops `load_extension` | `-U__wasi__` (the headers now stay usable with it) |
| Gnuplot | 6.0.2 | runs: dumb and svg terminals, data from a command (`"< cmd"`), `system`; `^C` in a loop needs `ORIVON_PREEMPT=1` | a distribution tarball lacks `src/beos`, `./configure --without-x` |
| tcc | mob | runs: `-E`, `-c` with errors, object files (x86-64 code, which nothing here runs) | the emulator as compiler output, for its `c2str` |
| ripgrep | 16.0.0 | builds untouched; `rg` over a folder says `unsupported platform` unless `-j1` or `--sort`: the `ignore` crate has no parallel walk for a target that is neither unix nor windows | the WASIX Rust toolchain and this library |
| fd | 10.5.2 | does not build: the `ctrlc` crate has nothing for WASI | also `--no-default-features` (jemalloc's configure has no WebAssembly) |
| tokei | 15.0.0 | does not build: the `home` crate has nothing for WASI | |
| binutils | 2.47 | runs: `as`, `ld`, `nm`, `objdump` for ARM, correct output, from a file and a pipe | `--disable-plugins` (its plugins are shared libraries, which the build with `fork` has not). It needed the compiler to preprocess silently (mended) |
| bat | 0.27.0 | does not build: `getrandom` 0.4 refuses the target (`Unknown version of WASI`) | |
| clingo | 5.8.3 | runs: 8 queens (92 models), `-t 4` threads, a program on standard input | CMake with `CMAKE_SYSTEM_NAME=Linux` and `-DCMAKE_SKIP_RPATH=ON` (CMake cannot rewrite an rpath in a WebAssembly file) |
| GAP | 4.16.1 | does not build: the `gap` program links `libgap.so`, and it has C++: shared libraries with `fork` are C only here | its bundled zlib and GMP do not cross build (`--with-zlib`, `--with-gmp`) |
| SWI-Prolog | 10.0.0 | runs: toplevel, `shell/1`, threads, big integers; `^C` in a running goal ends it (its loop is in `libswipl.so`, which takes no signal) | CMake with `-DCMAKE_SKIP_RPATH=ON`, `LD_LIBRARY_PATH` for the build, `-include stdio.h` (`pl-cstack.c` calls `popen` without it, beside `<execinfo.h>`, which a musl Linux lacks); `FE_UPWARD` and its fellows, which the library now names |
| OCaml | 5.5.2 | runs: `ocamlrun` and the bytecode compiler compile and run a program, `Sys.command`; the whole `make` did not end (over 90 minutes on a loaded machine, as each compile of the library runs on the host) | the emulator as compiler output, `STRIP=true`, an `awk` in the tree for the build |
| Erlang/OTP, R, Octave, DuckDB, Z3, Maxima on ECL, GNU Smalltalk, Chicken, SQLite's other extensions, hyperfine | | not tried (R and Octave need a Fortran compiler, which the toolchain has not) | |

## Faults the programs showed

Mended:

| Fault | Seen in |
|---|---|
| `wasixcc -E` wrote a warning to stderr, so older configure scripts found no headers (`limits.h` and others) | binutils |
| `-M` and `-MM` linked | |
| A program that loads libraries and has `main` in a static library did not link | OCaml |
| No `etext`, `edata` | mruby |
| No `<fpu_control.h>` | MiniSat |
| No `FE_UPWARD`, `FE_DOWNWARD`, `FE_TOWARDZERO` | SWI-Prolog |
| `errno` was declared with `thread_local` to C++ 98 | MiniSat |
| `-U__wasi__` broke the headers | SQLite |
| `kill(getppid(), 0)` failed for the first program | Chibi Scheme |
| The line about executable memory went into piped output | GForth |

Open:

| Fault | Smallest repro |
|---|---|
| `^C` ends a program that handles `SIGINT` while it computes; with `ORIVON_PREEMPT=1` it runs the handler, but not in a loaded library | `signal(SIGINT, h); while (!got);` and `kill` from the parent |
| A program with C++, shared libraries and `fork` cannot be built | GAP |
| CMake needs `-DCMAKE_SKIP_RPATH=ON` | clingo, SWI-Prolog |
| `sqlite3.c` does not compile: it takes `__wasi__` to mean no `mmap`, and `__linux__` to mean one | `./configure && make` in SQLite |
| Every program that loads libraries warns `function signature mismatch: main` at link | `int main(void)` with `-Wl,-pie` |
