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
tar -xf orivon-wasix-0.4.3-linux-x64.tar.xz
export PATH="$PWD/orivon-wasix-0.4.3-linux-x64/bin:$PATH"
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

**Recursion in a tab is bounded by the browser's own stack for calls**, whatever stack size the program asks for: near 8,000 small
calls in C. A C++ function with objects to clean up takes more of it: one that returned a `std::set` ended past 3,500 levels in the
`eh` build and past 1,750 in the `fork` build. The program then ends with `SIGSEGV`. `wasix-run` has 8 MiB for it, so the same program can pass there.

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
`orivon-cargo` is your own `cargo` ([rustup.rs](https://rustup.rs)) with a target of this kit's, `wasm32-orivon-linux-musl`: `cfg(unix)` and
`target_os = "linux"` hold, so a crate takes its Linux code and `Cargo.toml` stays as it is. The compiler is Rust 1.100.1 from
rust-lang.org, fetched once, about 120 MB; its standard library, over this C library, is in the kit.
```toml
# file: rust-app/Cargo.toml
[package]
name = "rust-app"
version = "0.1.0"
edition = "2021"

[dependencies]
libc = "0.2"
```
```rust
// file: rust-app/src/main.rs
fn main() {
    let sum: u32 = std::thread::spawn(|| (1..=8).sum()).join().unwrap();
    println!("rust, a thread says {sum}");
    println!("rust, a panic is caught: {}", std::panic::catch_unwind(|| panic!("on purpose")).is_err());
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
The program is `target/wasm32-orivon-linux-musl/release/rust-app.wasm`.

What to know:
- Starting programs (`std::process::Command`) needs no `fork`. `pre_exec`, another `uid` or `gid`, `chroot` and `libc::fork` do: build with
  `ORIVON_BUILD=fork`. There a panic ends the program, as with `panic = "abort"`.
- Whichever `libc` 0.2 a project asks for, it is built from the kit's, 0.2.192 with this library's numbers and structures; `libc` 1.0 is not known yet.
- The numbers of `errno` are not Linux's: compare with `libc::EAGAIN` or an `ErrorKind`, never with 11.
- A crate that writes machine code for each processor (`ring`, `aws-lc-rs`) or makes it while it runs (a JIT) needs its portable way, if it has one.
- `dylib` and `RTLD_NEXT` are not there, and a backtrace names no functions.
- Code only for the family `wasm` (`cfg(target_family = "wasm")`) is not taken; code for `target_arch = "wasm32"` is, and may expect a page's JavaScript.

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

Names go as on Linux: the first module that defines one gives it to all, a library's own calls included, in the order program, libraries it is
linked with, libraries opened with `RTLD_GLOBAL`, then the library itself. `-Wl,-Bsymbolic` gives a library its own names first, which also makes a
very large one load faster. The last `dlclose` runs a library's destructors and frees its memory.

## Limits
A program has 4 GB of memory at most, 3 GB if it can fork or shares memory with `mmap`; past it `malloc` answers `ENOMEM`.
A file name has 255 bytes at most and a path 4096, as on Linux. `licenses/README` in the kit says whose code is inside.

In a tab, one thread's calls end near 8,000 small frames, whatever its stack size, and all of a tab's programs share about 6 GiB and, on a
computer of 16 GB, some 350 threads: past that a start, a thread or memory fails with an errno. `RLIMIT_AS` and `RLIMIT_DATA` are read back and
not enforced. A call on a file waits as long as the disk takes. Locks are kept by one program and those it
starts: programs started apart, or in another tab, hold a file one at a time.

A program that uses `setjmp` or a shared library, built with an earlier kit, is built again: a library linked before keeps its old behaviour.

`examples/` in the kit builds real programs to copy from: bash, git, SQLite, curl with OpenSSL, CPython, c-ares. Run one in
an empty folder: `bash <kit>/examples/sqlite.sh`.

`-ffast-math` and `-ffp-contract=fast` are safe as the kit compiles. With `-mrelaxed-simd`, which it leaves out, this compiler puts the
operands of `a * b + c` in the wrong order: a program that asks for that flag needs `-ffp-contract=off` as well.

`p[-sizeof(x)]`, a negative constant of an unsigned type as an index, reads the word before `p`, as on Linux. C leaves it undefined, and
this compiler alone would read outside the memory. The kit finds such a file and compiles it again with `-fwrapv-pointer`.

Maths sets `errno` as on Linux (`EDOM`, `ERANGE`). `-fno-math-errno` or `-ffast-math` leaves it out, and is worth it in a loop of `sqrt` over an array,
which then runs up to three times as fast.

Compile all of a program with one version of the kit, its static libraries too.

A program built with the kit 0.1.0 that has threads can be given the same memory twice, by `malloc` and by `mmap`: build it again.
A program built with a kit before 0.3.0 that uses `setjmp` or shared libraries is built again too, its libraries with it: one linked before keeps its old behaviour.
An object or library compiled with 0.2.0 that is linked by 0.3.0 gets from `getrusage` the two times and nothing more: its `ru_maxrss` stays unset.
A program built with a kit before 0.3.0 that calls `vfork` in a `vfork` child is ended there, which C leaves undefined: build it again, and it works.

**C++ that the kits 0.3.0 to 0.4.1 compiled in `eh` or `pic` is compiled again, its libraries too.** Those kits let a function that ends in a call give up its
memory first, also where the call hands on a structure by value (`void update(const Rect &r) { draw(r); }` with `void draw(Rect)`): the called function then reads
other numbers, and nothing says so. This kit asks for no such call, and its linker refuses a file that has one and names it. Where one of those kits stays in use, add
`-fno-optimize-sibling-calls` to every C++ command (`CXXFLAGS`). C, the builds with fork, and the kits before 0.3.0 are not concerned, unless you passed `-mtail-call`.

So a C++ function that calls itself at its end is a real call here, where gcc makes a loop of it: past some 100,000 calls deep the stack is full. Coroutines and
`[[clang::musttail]]` leave no frame behind, as always. For a file that needs the loop, add `-foptimize-sibling-calls` to its command: the linker says if it cannot have it.

A precompiled header works as with clang on Linux, by hand, in Meson and in CMake: `orivon-c++ -O2 all.hpp` makes `all.hpp.pch`, and a file compiled with
`-include all.hpp` or `-include-pch all.hpp.pch` takes it. It holds for the build (`ORIVON_BUILD`) and the flags it was made with, `-flto` among them, and for the text it
was made from: for others the compiler refuses it and says what differs. Make it again then.
C++20 coroutines compile at every level, `-O0` too.

`VERSION` in the kit names the commit of its source, for a licence that asks for the exact source of what you distribute.

`dlsym` finds the program's own functions, and of the C library's in a program linked without `dlopen` (`eh`, `fork`) those the program calls and those whose
name stands in its data, as in `dlsym(RTLD_DEFAULT, "strdup")` or a GtkBuilder file that is linked in. A name that is only known as the program runs, read from a file say, is
asked for at the link: `-Wl,--export=strcmp`; `dlerror` says so. In a Rust program `dlsym` finds none of the C library's by itself. Numbers round to the nearest: `fesetround` refuses every other way.

## What the compiler does differently from one for a PC
| In a C program | What it finds here |
|---|---|
| Sizes | Those of a 32-bit Linux: `long` and pointers have 4 bytes, `long double` 16, `char` is signed. `long long` and `double` are aligned to 8, where i386 has 4. `__int128` is there |
| `uint`, `ushort`, `ulong` | `<stdlib.h>` brings them, as glibc's does, unless you ask for strict C (`-std=c99`). A `typedef uint64_t ulong;` of your own is an error beside it, as on a 32-bit Linux |
| `wint_t` | Signed, where Linux has it unsigned: compare with `WEOF`, not with `<` or `>`, and give a `switch` a cast. Compiled C++ libraries carry the type in their names, so it stays |
| Undefined conversions | A `double` too large for an `int` gives the largest or smallest one, and NaN gives 0, as on ARM. `INT_MIN % -1` is 0; `INT_MIN / -1` and a division by 0 are `SIGFPE` |
| `__builtin_trap()` | `SIGABRT`, or `SIGILL` where the program handles that |
| `-fsanitize=undefined` | Add `-fsanitize-trap=undefined`: the first fault ends the program. The messages need a library the kit does not have |
| `-fsanitize=address`, `thread`, `leak`, `memory`, and `-fopenmp` | Not there: the link or the compiler refuses. Look for memory faults in a build for Linux |
| `ifunc`, inline assembly, `_Float16`, `__builtin_setjmp`, `-march=`, `-msse2` | Not there: build the plain C version. Code of SSE or AVX intrinsics compiles with `--config=<sysroot>/include/compat/x86.cfg` in place of `-msse2`. `asm("" ::: "memory")` and `asm("" : "+r"(x))` work |
| `__builtin_return_address(0)` | NULL |
| Labels as values, sections with `__start_` and `__stop_`, `weak`, `alias`, constructors by priority, `cleanup`, unaligned reads, atomics of a structure, `-flto` | As on Linux |
| A destructor function (`__attribute__((destructor))`) | Runs in turn with what `atexit` was given and with the destructors of C++ objects, the last registered first. On Linux those functions come after all the others when the program ends |
| `LD_PRELOAD` | The library loads first and answers the calls the program's shared libraries make. The program's own calls of the C library stay as they are, since that library is inside the program: the console names the functions. To replace one there, define it in the program |

## Old C
Old C builds as gcc 13 takes it: a missing type or declaration is a warning, and an error with `-Werror`.
A function that a file declares otherwise than another defines it (`int foo();`, `void tputs()`, no declaration at all) is called as on a 32-bit Linux: arguments
too many are dropped, missing ones are 0, a result that is not there is 0, and a function with `...` finds what it was given. `-fcommon` makes one variable of an
`int x;` in several files. A function declared with `...` and defined without is the exception: it reads wrong arguments and nothing says so. Give it its real declaration.

## When a build is refused
| Message | What to do |
|---|---|
| `fork() is not in the "eh" build` | Build everything with `ORIVON_BUILD=fork`. If the children only `exec`, `vfork` or `posix_spawn` also work in `eh` |
| `a shared library needs ORIVON_BUILD=pic` | Use `pic`, or link the code statically |
| `undefined symbol: <name>` | The library has no such function yet. Turn the feature off (`--disable-...`), or check that every `-l` was built by this kit |
| a `configure` check that says `no` | `config.log` in that folder has the compiler's own error. A check that must run a program takes `name=value` on the command line |
| `duplicate symbol: <name>` of a variable | Two files define it, which gcc took before version 10: add `-fcommon` |
| `type specifier missing`, `call to undeclared function`, or a `configure` that says the compiler `cannot create executables` | A source older than the compiler, which a current clang on Linux refuses too: add `-Wno-implicit-int -Wno-implicit-function-declaration` to `CFLAGS` |
| `warning: function signature mismatch: <name>` with `it is given the bits` | Two files disagree about `<name>`: one takes an integer where the other gives a floating-point number, or the other way round. The call runs, as on Linux with another number than was meant. Correct the declaration |
| `error: <program> is not valid WebAssembly: function ...` | The compiler wrote code that no engine takes. `already so in <file>` names the object or library to compile again with this kit: C++ that the kit 0.3.0 compiled with `-fstack-protector`, `-strong` or `-all` can be such a file |
| `error: <program> hands on structures that are gone when they are read` | C++ from a kit between 0.3.0 and 0.4.1, or compiled with `-foptimize-sibling-calls`. `made so in <file>` names what to compile again without it. `ORIVON_GONE_FRAMES=warn` in the environment links all the same: for a library you cannot build again and whose named functions you do not call |
| `error: function signature mismatch: <name>` with `no conversion` | One file gives a vector where the other takes a number. Both files are named |
| `relocation ... recompile with -fPIC` | One object came from another build. `make clean` and build all of it with one `ORIVON_BUILD` |

## Options read when a program starts
Set them in the program's environment (`wasix-run --env NAME=value`, or `env` of `spawn`).

| Variable | What it gives |
|---|---|
| `ORIVON_CALL_CASTS=0` | Turns off what is on without it: a call through a function pointer of another type works as on Linux, where `=0` ends the program there |
| `ORIVON_NULL_CHECKS=1` | A read or write near address 0 raises `SIGSEGV`, as on Linux, instead of going on |
| `ORIVON_PREEMPT=1` or `=0` | A thread that only computes takes its signals at the head of its loops, so Ctrl-C ends or interrupts a long loop. On by itself for a program that can arm a timer (`alarm`, `setitimer`, `timer_create`) and for one started in a terminal (`wasix-run --tty`), off otherwise; `1` turns it on, `0` off |

## Where Orivon says what it has to say
A program's stderr holds what the program wrote and nothing else, as on Linux: tests and scripts that compare it work. Where the
program crashed (the reason and the stack), a call the system does not have, and what a function does otherwise than on Linux
(`mprotect` takes no access away, a shared mapping of a file is a copy) is said once for each program, in the page's console: the
browser's developer tools, tab Console. `wasix-run` prints it on its own stderr when that is a terminal. When it is a file or a
pipe, set `ORIVON_WASIX_NOTES=1` in the environment of `wasix-run`:

```bash
ORIVON_WASIX_NOTES=1 wasix-run hello.wasm 2> log.txt
```

A program that cannot be started at all is an error, never a note: the child's `error` event, or a line and status 126 or 127 from
`wasix-run`. A program built with an older kit writes some of these lines on its stderr by itself: build it again.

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
A network grant for `*:*` does not cover this computer's own ports: ask for `localhost:*`, or a connect there answers `EACCES`.

`'exit'` comes when the first program ends and `'close'` when the last holder of its output does. `child.kill('SIGKILL')` ends that one program;
`process.kill(-child.pid, 'SIGKILL')` ends the ones it started too.

What the site ships is a file of root's to the program: it reads it and never writes it, removes it or takes its name (`EACCES`). The folder it is in is the program's: new files
go beside it and stay for the next visit. So copy a default configuration to a name of the program's own before changing it.

## Why it does not run in other WASIX runtimes
The C library asks for what WASIX has no function for (file locks, signals with data, sockets by path, `/proc` and more) through one
import of Orivon's own, `orivon_32v1.syscall`, numbered as Linux's system calls. Orivon's host, which `wasix-run` also runs,
provides it. Another runtime has no such import and refuses to load the file.
