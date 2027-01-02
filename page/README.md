# page/: native add-ons on a page's own thread

`udx-native`, `sodium-native`, `quickbit-native`, `simdle-native`, `crc-native` and `rabin-native`, each as a small WebAssembly program for the code of a page, where
a program that starts a Bare worker has them inside `bare.wasm`. An Electron app that runs HyperDHT in its main process finds them where it requires them.

They are plain WASI programs over Node-API (emnapi), which `plugin/runtime/page/load.cjs` loads: no thread, no shared memory, so no cross-origin
isolation. The packages' own bindings and libraries are compiled as published, with no patch, at the versions of `deps.json` here, which need not be the ones in
`bare.wasm`: the page gets each package's JavaScript with its program. What is written here is what they stand on:

| Path | What it is |
|---|---|
| `deps.json`, `fetch.mjs` | The sources, each with its full commit, and what puts them into `src/` |
| `uv/uv.h`, `uv/uv.c`, `uv/udp.c` | The part of libuv they ask for. There is no loop that waits: the page's event loop calls `page_turn()` while there is something for it to do |
| `uv/udx-io.c` | libudx's `io.h`, which asks a system past libuv |
| `uv/page.h`, `uv/napi.c` | What `uv/` asks of the page, and how it crosses |
| `uv/plain.c`, `uv/addon.h` | The same for an add-on that only computes and asks the page for nothing; what both have in common |
| `uv/napi-names.h` | The Node-API functions that need Node itself, answered in `napi.c` |
| `build.sh` | Builds them into `build/page/` |
| `tests/package.test.cjs` | The add-ons out of the npm package, loaded as a page loads them; `tests/package.sh` runs it |
| `tests/suites.sh` | Each package's own suite, natively and over these. `tests/differences.txt` lists what fails and why |
| `tests/agree.cjs` | The four that only compute, whose suites are short: the same calls natively and over these, on random input |
| `../plugin/runtime/page/` | The other side: sockets, timers, names and cards over the page's `dgram`, `timers`, `dns` and `os`, and a binding for each |

`build.sh` needs what is not in the repository: the sources `fetch.mjs` gets (30 MB), two header packages from npm (`package-lock.json`), and the
compiler `toolchain.sh` gets by its version and hash (a wasi-sdk and binaryen, 300 MB to fetch).

## Three things a page does otherwise

**Memory.** The packages' JavaScript makes the native structures as its own buffers and hands them over. An add-on sees its own memory alone, so each
buffer stands for a structure there (`udx-native.cjs`), and bytes are copied in and out. Nothing handed to an app is a view of that memory: it would end
when the memory grows.

**A bind answers at once.** `socket.bind(0)` answers a port in the same call, and a page opens its sockets later. The port is picked here, among those
the site may open, and the page is asked for that one; what is sent meanwhile waits. Where another program holds it, another is picked and the socket's
own port follows. A bind of a named port that another program holds cannot fail in the call: the socket goes to another port and the console says so.
The rest of a system's ways is in `sockets.cjs` too: what was given to a socket leaves ahead of its close, a port that is given up is free at once, and a
socket the browser ends is opened again on its port. One that may not open is said on the console and told to the socket's own `error` listeners.

**A hidden tab keeps bad time.** Its timers run once a minute, and a connection has to speak more often than that. While the page is hidden a Worker
tells it when its next timer is due (`clock.cjs`), for the timers of libudx and for the JavaScript ones of what stands on it.

## Limits

- The packages' JavaScript has to be of the version the program is built from (`INTERFACES.md`, C7).
- A call costs one to four microseconds, most of it Node-API's: in `quickbit-native`, scans of a large field are many times faster than the JavaScript of
  `quickbit-universal`, and looking at or setting one bit is slower.
- Memory cannot be locked or protected: `sodium_mlock` and `sodium_mprotect_*` answer yes and do nothing. A browser has no way to.
- There is no thread: `crypto_pwhash_async` and the other `_async` calls are answered later but hold the page while they work.
- The memory a password hash takes stays with the page: a WebAssembly memory never becomes smaller.
- A probe for a larger packet may be cut up on the way: a page cannot forbid it.
- A callback's promises run when the page's task ends, not after each callback.

## The storage packages

`rocksdb-native` and `fs-native-extensions` in a page's code are not built as programs of their own: `bare.wasm` holds both add-ons. Each keeps its
published JavaScript, and its `binding.js` is answered by a stand-in that sends the calls to one `bare.wasm` running `storage/helper.js`, started
at the first call. A handle is a number the page picks, so a call that answers a handle natively at once does so here.

| Path | What it is |
|---|---|
| `storage/helper.js`, `storage/lay.sh` | The script the program runs, and what lays it out to be bundled |
| `../plugin/runtime/page/rocksdb-native.cjs`, `fs-native-extensions.cjs` | The two bindings |
| `../plugin/runtime/page/storage/` | The messages, the start of the program and of the lock thread, and the locks |
| `tests/storage-suites.sh` | Each package's suite, and those that stand on them, natively and over the stand-ins |
| `tests/storage-bench.sh` | The same work natively, over the stand-ins and in a worker |
| `../tests/storage-toy/` | A site with a Corestore in its page and a worker on the same folder, in a browser |

**Locks are the page's.** A lock is on a descriptor of the page's `fs`, and `fsx.tryLock` answers in the call. The page keeps the ranges as Linux
keeps those of open file descriptions, and holds one Web Lock for each locked file, by the name the host takes for a program's lock. A thread of its
own holds them, and the page waits in place for its answer: that needs a cross-origin isolated page. A database is handed no descriptor by the
program: the page lets its lock go as it suspends, takes it as it resumes and closes the file as it closes.

**Which file a descriptor is** comes from the shim's table of open files, which the plugin finds in the shim the site is built with.
