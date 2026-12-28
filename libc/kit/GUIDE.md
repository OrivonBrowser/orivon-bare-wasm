# orivon-wasix: Linux programs for a web page

This kit compiles C and C++ programs written for Linux to WebAssembly (WASIX). They run in a Web3site opened in Orivon, and on your
computer with `wasix-run`. You need Node.js 24 or later, `curl`, `tar`, `make` and, for autoconf projects, your computer's own C compiler.

## A first program
Save this as `hello.c` in the folder that holds the archive:
```c
// file: hello.c
#include <stdio.h>
int main(void) { puts("hello from WebAssembly"); return 0; }
```

Then five commands (the third downloads the compiler once, about 210 MB):
```bash
tar -xf orivon-wasix-0.2.0-linux-x64.tar.xz
export PATH="$PWD/orivon-wasix-0.2.0-linux-x64/bin:$PATH"
orivon-setup
orivon-cc hello.c -o hello.wasm
npx --yes --package=orivon-shim wasix-run hello.wasm
```

On a Mac, take the `darwin-arm64` or `darwin-x64` archive. To keep `wasix-run` as a command (`npm` may need a prefix of your own):
```bash
npm install --global orivon-shim
wasix-run hello.wasm
```

`wasix-run --dir <folder> program.wasm` gives the program that folder as `/` (empty without it). The kit's folder may be moved at
any time. `ORIVON_DOWNLOADS=<folder> orivon-setup` keeps the downloads and uses them again.

## Which build
Set `ORIVON_BUILD`, or pass `--orivon-build=<name>` to the compiler. All objects and libraries of one program use the same build.

| `ORIVON_BUILD` | For a program that | It cannot use |
|---|---|---|
| `eh` (default) | uses C++ exceptions, `setjmp`, threads, sockets, `posix_spawn`, `vfork` then `exec` | `fork`, `dlopen` |
| `fork` | calls `fork` (shells, servers, Perl, Python), in C or in C++ with its exceptions | `dlopen` |
| `pic` | loads plugins with `dlopen` | `fork` |
| `forkpic` (if the kit has it, see `VERSION`) | needs both `fork` and `dlopen` | |

```c
// file: forks.c
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
int main(void) {
	if (fork() == 0) { puts("in the child"); return 0; }
	wait(0); puts("in the parent");
}
```

```bash
ORIVON_BUILD=fork orivon-cc forks.c -o forks.wasm && wasix-run forks.wasm
```

C++ with exceptions needs no flag:
```cpp
// file: exceptions.cpp
#include <iostream>
#include <stdexcept>
int main() { try { throw std::runtime_error("caught"); } catch (const std::exception &e) { std::cout << e.what() << std::endl; } }
```

```bash
orivon-c++ exceptions.cpp -o exceptions.wasm && wasix-run exceptions.wasm
```

## What a program is told
The compiler defines `__linux__` and `__unix__`, as on Linux, and takes `__wasi__` back: many projects switch off signals,
processes, sockets, terminals or file locks when they see it. `__wasm__` and `__wasm32__` stay, and `__orivon__` names this
system. CMake and Meson are told `Linux`, `configure` is given `wasm32-unknown-linux-musl`, and `uname` answers `Linux`.
For a source written for WASI, set `ORIVON_WASI=1` while compiling, or add `-D__wasi__`.

## configure and make
`orivon-configure` runs `./configure` with the kit's tools. For an autoconf script it also gives the target and the answers a cross
build cannot measure. Libraries installed into `ORIVON_PREFIX` are found by the compiler, `pkg-config` and CMake afterwards. zlib,
whose `configure` is its own:
```bash
curl -fsSLO https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz
tar -xf zlib-1.3.1.tar.gz
export ORIVON_PREFIX="$PWD/deps"
(cd zlib-1.3.1 && orivon-configure --static --prefix="$ORIVON_PREFIX" && make libz.a && make install)
```

```c
// file: uses-zlib.c
#include <stdio.h>
#include <zlib.h>
int main(void) { printf("zlib %s, crc %08lx\n", zlibVersion(), crc32(0, (const unsigned char *)"orivon", 6)); }
```

```bash
orivon-cc uses-zlib.c -lz -o uses-zlib.wasm && wasix-run uses-zlib.wasm
```

An autoconf program that forks, dash. Its `configure` records `orivon-cc --orivon-build=fork`, so `make` needs no variable:
```bash
curl -fsSL -o dash.tar.gz http://archive.ubuntu.com/ubuntu/pool/main/d/dash/dash_0.5.12.orig.tar.gz
tar -xf dash.tar.gz
(cd dash-0.5.12 && ORIVON_BUILD=fork orivon-configure && make)
wasix-run dash-0.5.12/src/dash -c 'echo $((6 * 7)) | { read answer; echo "dash says $answer"; }'
```

A script that cannot be crossed (`cannot run test program while cross compiling`, or `can't be cross compiled`) is run with
`ORIVON_CHECKS=run`: every check program it builds then runs on the host, which needs `wasix-run` on `PATH` and takes longer.
```sh
ORIVON_CHECKS=run ORIVON_BUILD=fork orivon-configure
```
A program that `make` builds and then runs (bc's `fbc`) is still a cross build's limit.

## CMake
```cmake
# file: cmake-app/CMakeLists.txt
cmake_minimum_required(VERSION 3.20)
project(app C)
find_package(ZLIB REQUIRED)
add_executable(app app.c)
target_link_libraries(app ZLIB::ZLIB)
enable_testing()
add_test(NAME app COMMAND app)
```
```c
// file: cmake-app/app.c
#include <stdio.h>
#include <zlib.h>
int main(void) { printf("cmake, zlib %s\n", zlibVersion()); }
```

```bash
kit="$(dirname "$(dirname "$(command -v orivon-cc)")")"
cmake -S cmake-app -B cmake-app/build -DCMAKE_TOOLCHAIN_FILE="$kit/share/orivon.cmake" -DORIVON_BUILD=eh
cmake --build cmake-app/build
ctest --test-dir cmake-app/build -V
```

## Meson
Export `ORIVON_BUILD` for `meson` and `ninja` when the build is not `eh`.
```meson
# file: meson-app/meson.build
project('app', 'c')
test('app', executable('app', 'app.c', dependencies: dependency('zlib')))
```
```c
// file: meson-app/app.c
#include <stdio.h>
#include <zlib.h>
int main(void) { printf("meson, zlib %s\n", zlibVersion()); }
```

```bash
meson setup meson-app/build meson-app --cross-file "$kit/share/orivon.meson"
meson test -C meson-app/build -v
```

## Rust
`orivon-cargo` is your own `cargo` ([rustup.rs](https://rustup.rs)) with the WASIX Rust compiler and this library. That compiler is
fetched once, about 420 MB; there is none for a Mac with an Intel processor.
```toml
# file: rust-app/Cargo.toml
[package]
name = "rust-app"
version = "0.1.0"
edition = "2021"

[dependencies]
libc = "0.2"

[patch.crates-io]
libc = { git = "https://github.com/wasix-org/libc", branch = "wasix-0.2.186" }
```
```rust
// file: rust-app/src/main.rs
fn main() {
    let sum: u32 = std::thread::spawn(|| (1..=8).sum()).join().unwrap();
    println!("rust, a thread says {sum}");
}
```
```rust
// file: rust-app/src/bin/forks.rs
fn main() {
    let child = unsafe { libc::fork() };
    if child == 0 { println!("rust, in the child"); return; }
    let mut status = 0;
    unsafe { libc::waitpid(child, &mut status, 0) };
    println!("rust, the child ended with {}", libc::WEXITSTATUS(status));
}
```

```bash
orivon-setup rust
(cd rust-app && orivon-cargo run --release --bin rust-app)
(cd rust-app && ORIVON_BUILD=fork orivon-cargo run --release --bin forks)
```
The program is `target/wasm32-wasmer-wasi/release/rust-app.wasm`. A crate that knows each system by name needs a version that knows
WASIX, as `libc` above: [wasix-org](https://github.com/wasix-org) has `tokio`, `mio`, `socket2` and others. `tokio::process`,
`tokio::signal` and a child that reads a pipe of `std::process` to its end do not work: that is in WASIX's Rust, and `libc` has the
calls that do.

## A project's tests, and files it reads
`ctest` and `meson test` run what you built through `wasix-run` by themselves, once that is installed. Automake does with
`make check LOG_COMPILER=wasix-run`. A test script that starts a program by its path cannot: your computer does not run
WebAssembly by itself. A program sees the files of its own folder (`wasix-run --dir`), never your computer's: a library that
reads some at run time is told the place Linux has them, not your `ORIVON_PREFIX`. For ncurses (htop, nano):
`--disable-db-install --with-default-terminfo-dir=/usr/share/terminfo --with-terminfo-dirs=/usr/share/terminfo`.

## Plugins with dlopen
```c
// file: plugin.c
int answer(void) { return 42; }
```
```c
// file: host.c
#include <dlfcn.h>
#include <stdio.h>
int main(void) {
	void *plugin = dlopen("/plugin.so", RTLD_NOW);
	if (!plugin) { puts(dlerror()); return 1; }
	printf("the plugin says %d\n", ((int (*)(void))dlsym(plugin, "answer"))());
}
```

```bash
mkdir -p plugins
ORIVON_BUILD=pic orivon-cc -shared plugin.c -o plugins/plugin.so
ORIVON_BUILD=pic orivon-cc host.c -o host.wasm
wasix-run --dir plugins host.wasm
```

A program that forks and loads a plugin is built, with its plugins, as `forkpic`:
```c
// file: both.c
#include <dlfcn.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
int main(void) {
	void *plugin = dlopen("/plugin.so", RTLD_NOW);
	if (!plugin) { puts(dlerror()); return 1; }
	int (*answer)(void) = (int (*)(void))dlsym(plugin, "answer");
	if (fork() == 0) { printf("the child asks the plugin: %d\n", answer()); return 0; }
	wait(0);
}
```

```bash
ORIVON_BUILD=forkpic orivon-cc -shared plugin.c -o plugins/plugin.so
ORIVON_BUILD=forkpic orivon-cc both.c -o both.wasm
wasix-run --dir plugins both.wasm
```

## Limits
A program has 4 GB of memory at most, 3 GB if it can fork or shares memory with `mmap`; past it `malloc` answers `ENOMEM`.
A file name has 255 bytes at most and a path 4096, as on Linux. `licenses/README` in the kit says whose code is inside.

`examples/` in the kit builds real programs to copy from: bash, git, SQLite, curl with OpenSSL, CPython, c-ares. Run one in
an empty folder: `bash <kit>/examples/sqlite.sh`.

`-ffast-math` and `-ffp-contract=fast` are safe as the kit compiles. With `-mrelaxed-simd`, which it leaves out, this compiler puts the
operands of `a * b + c` in the wrong order: a program that asks for that flag needs `-ffp-contract=off` as well.

A program built with the kit 0.1.0 that has threads can be given the same memory twice, by `malloc` and by `mmap`: build it again.
`VERSION` in the kit names the commit of its source, for a licence that asks for the exact source of what you distribute.

## When a build is refused
| Message | What to do |
|---|---|
| `fork() is not in the "eh" build` | Build everything with `ORIVON_BUILD=fork`. If the children only `exec`, `vfork` or `posix_spawn` also work in `eh` |
| `a shared library needs ORIVON_BUILD=pic` | Use `pic`, or link the code statically |
| `undefined symbol: <name>` | The library has no such function yet. Turn the feature off (`--disable-...`), or check that every `-l` was built by this kit |
| a `configure` check that says `no` | `config.log` in that folder has the compiler's own error. A check that must run a program takes `name=value` on the command line |
| `relocation ... recompile with -fPIC` | One object came from another build. `make clean` and build all of it with one `ORIVON_BUILD` |

## Options read when a program starts
Set them in the program's environment (`wasix-run --env NAME=value`, or `env` of `spawn`).

| Variable | What it gives |
|---|---|
| `ORIVON_CALL_CASTS=0` | Turns off what is on without it: a call through a function pointer of another type works as on Linux, where `=0` ends the program there |
| `ORIVON_NULL_CHECKS=1` | A read or write near address 0 raises `SIGSEGV`, as on Linux, instead of going on |
| `ORIVON_PREEMPT=1` or `=0` | A thread that only computes takes its signals at the head of its loops, so Ctrl-C ends or interrupts a long loop. On by itself for a program that can arm a timer (`alarm`, `setitimer`, `timer_create`) and for one started in a terminal (`wasix-run --tty`), off otherwise; `1` turns it on, `0` off |

## From a Web3site
Ship the file with your site and start it as Node starts a program. The site's page uses `orivon-shim` (or an Orivon SDK build):
```js
import { spawn } from 'node:child_process'
const child = spawn('./hello.wasm', [], { env: { ORIVON_PREEMPT: '1' } })
child.stdout.on('data', (bytes) => { document.body.append(new TextDecoder().decode(bytes)) })
child.on('exit', (code) => console.log('ended with', code))
child.on('error', (error) => console.log('not started:', error.message))
```

The site's manifest (`/.well-known/orivon.json`) lists the file in `assets` and asks `"crossOriginIsolated": true`; without
that no program starts. The path is on the site's own origin. The program has what the site has: its files, its network grant, nothing of the computer.

## Why it does not run in other WASIX runtimes
The C library asks for what WASIX has no function for (file locks, signals with data, sockets by path, `/proc` and more) through one
import of Orivon's own, `orivon_32v1.syscall`, numbered as Linux's system calls. Orivon's host, which `wasix-run` also runs,
provides it. Another runtime has no such import and refuses to load the file.
