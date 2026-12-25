# Rust and C++ programs, unpatched

Recipes: `rust.sh`, `boost.sh`, `libcxx.sh` in this folder (`test-linux` then `test-host`). Counts are of the tests
that pass on the computer that ran them, with its own compiler.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| Rust program with `libc` | full | fork, signals, pipes, Unix sockets, poll work; build with the WASIX Rust toolchain and link this library as `rust.sh` shows. |
| `fork()` from Rust | different | Only in the build without C++/wasm exceptions, and the program needs `wasm-opt --asyncify` after cargo. |
| `mio` | different | WASIX's fork of the crate (`[patch.crates-io]`); TCP and pipes work; its `UnixStream` is not there, use `libc`. |
| `tokio` runtime, time, TCP, files, `spawn_blocking` | full | With WASIX's fork of tokio. |
| `tokio::process` | limit | Panics: WASIX Rust's `std::os::wasi::process` handle conversions are unimplemented. |
| `tokio::signal` | limit | The future never fires: tokio's WASI signal driver is not woken. `libc::sigaction` and `signalfd` work. |
| `std::process` with a piped stdin | limit | The child never sees the end of input: WASIX Rust's pipes are not close-on-exec. Output and `Stdio::null` work. |
| `std::net` `local_addr()` | limit | Answers the address given to `bind`, so port 0 stays 0; `libc::getsockname` answers the real one. |
| `nix`, Unix socket types of `std` | limit | Not there for WASI targets in Rust; the calls they stand for work through `libc`. |
| `ExitStatus` of a killed child | limit | Rust's std reads a child killed by a signal as success; `libc::waitpid` tells the signal. |
| `std::fs::read_dir`, `std::filesystem` listings | full | `struct dirent` keeps `d_type` and `d_name` where the toolchain's libc++ and std read them. |
| Boost.Context | full | Build it as `context-impl=ucontext`; 4 of 4. |
| Boost.Filesystem | full | 16 of 16; compile with `-U__wasm`, or Boost takes the target for classic WASI and refuses `current_path` and `canonical`. |
| Boost.Interprocess | different | 82 of 84; the two named-condition tests do not compile here (mutex types mismatch), though they do on glibc. |
| Boost.Process v2 | full | 6 of 6: `fork` and C++ exceptions work in one program. |
| Boost.Asio | full | 142 of 142. |
| libc++ threads, filesystem, `<chrono>` | different | 677 of the 752 that pass on Linux (libstdc++): the rest need time zones the toolchain libc++ lacks, or are thread-timing tests. |
| thread synchronisation speed | different | A new thread starts in 1 to 135 ms on a busy machine; libc++'s `lost_wakeup` passes in 673 s there. |
| named locales in streams and `<chrono>` formats | different | `fr_FR`, `ja_JP` are accepted and format as `C`, as on a Linux without locale data. |
| `std::chrono` UTC, TAI, GPS clocks, `time_point++` | limit | Not in the toolchain's libc++ (no time zone database). |
| `pthread_join` of itself, `thread::join` | full | `EDEADLK`, as glibc. |
| `setrlimit(RLIMIT_NPROC)` | different | Accepted and not enforced: threads are still created. |
