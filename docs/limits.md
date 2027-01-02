# Limits

What a program, an app or a package gets less of when it runs with orivon-bare-wasm 0.4.0 in a tab of Orivon 0.2.2, built with `orivon-sdk` 0.12.0.

A limit marked with a star (\*) has its cause in Orivon, or in the browser engine under it, and every program in a site meets it. [Limitations](https://docs.orivonstack.com/docs/build/limitations) of Orivon lists the causes. The others are limits of this package.

The last column says whether a limit can be fixed:

- **Can be fixed**: not built yet, and nothing stands in the way.
- **Needs a change in Orivon**: this package cannot do it alone, and the browser could offer it.
- **Not looked into yet**: nobody has checked whether it can be built.
- **No way today**: neither the web engine nor Electron offers a way to do it.
- **Blocked on purpose**: refused to protect the person who uses the site, or left out for a licence. The line says what.

## Start a worker or a program

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Starts a worker from a worker with `bare-sidecar` | Requiring it throws: it has a Bare program for each system and none for WASIX, so a worker cannot start another worker as a process. | Start the second worker from the page with `PearRuntime.run()`, or use a thread (`bare-thread`, `bare-worker`) in the worker. | Can be fixed |
| Hands a Bare file to `worker_threads`, `bare-worker` or `utilityProcess` in the main process of the page | Nothing starts it there: they run the JavaScript of Node, or run in Bare alone. The build says so, with the line. | `PearRuntime.run(entrypoint, args)` or `new Sidecar(entrypoint, args)`. | Can be fixed |
| Runs `bare` with `exec`, `execFile` or `spawnSync` | Only `spawn('bare', [file])` starts the worker, and the options of the command itself are left out. The build gives the line of any other call. | `spawn('bare', [file, ...args])`, with `orivon-sdk` 0.5.0 or later. | Can be fixed |
| Makes a `PearRuntime` in the main process of the page | `new PearRuntime()` throws, and the build says where: the updater of the package, its Corestore and its Hyperswarm are not in the page. | `PearRuntime.run(entrypoint, args)` starts the worker. Make the instance there if you need its store. | Blocked on purpose |
| Runs a `pear://` link | It throws: an app on the peer-to-peer network is not fetched and run. A path and a `file:` address of the app itself start its worker. | Bundle the program as a worker of your app. | Not looked into yet |
| Uses `pear run`, `pear install`, `pear stage` or the `Pear` global | A site has none of them. `orivon-sdk init` stops at a project that `pear run` starts, and says what to do. | Start the program with `bare`, and use `pear-runtime` for what the global did. | Can be fixed |
| Lets `pear-runtime` update a program | It finds no installed program to replace, so nothing is updated. A site changes when its developer publishes it again. | Publish the site again. Start the program with `--no-updates` where it has the option. | Blocked on purpose \* |
| Starts a daemon with `bare-daemon` | `daemon.spawn()` throws: a program in a tab starts no daemon. The host could keep one until the tab closes, which is not built. | Do the work in the program itself, or pass `--no-updates` where the daemon is an updater. | Can be fixed |
| Runs a service or a seeder | The program runs in the tab and ends with it. It gets no signal when the tab closes. | Keep the tab open, or run the program natively on a computer that is on. | Needs a change in Orivon \* |
| Starts `node` or `bash` through `tt-native` | A page has no programs of a computer. A program that the site brings works. | Ship the program as WebAssembly. | Blocked on purpose \* |
| Opens a terminal with `pty-native` | `ENOSYS`: the program is built without `fork`. | Run the command as a program of its own from the page, with the `terminal` option of `spawn`. | Can be fixed |
| Gives a child a fourth stdio pipe, or more | A child gets stdin, stdout, stderr and IPC as far as tested. Entries past the third fail. | Send over one pipe or IPC. | Can be fixed |
| Runs `bare-make`, `bare-build` or `bareclaw` in a worker | They throw where they need a program or an add-on for the computer they run on. `bare-apk`, `bare-app-image` and `bare-device` load, and their tools are not there. | Run them on your computer, as part of your build. | Blocked on purpose \* |
| Connects to a server whose address the worker works out as it runs | The site does not ask for the address, so Orivon refuses the connection, and a look-up ends with `EAI_NONAME`. The build gives the line, or the names of the packages, and what to write. | List it in `orivon.json` under `capabilities.net.tcp`, or under `net.udp` for a socket of `bare-dgram`. | Not looked into yet \* |

## Programs of the terminal

These come from the terminal page of `orivon-sdk`.

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Reads a file of the person | The program reads and writes the private files of the site only. The page has no way to hand it a file of the person, or to take one out. | Ship the files it reads with `terminal.files`. Print what the person is to keep, and copy it from the terminal. | Can be fixed \* |
| Presses Ctrl+W or Ctrl+T | Ctrl+W, Ctrl+T, Ctrl+N and the like act on the browser and do not reach the program. Ctrl+V pastes and sends no `^V`. Ctrl+C copies while text is selected. | Give the program another key for what it has on one of those. | Needs a change in Orivon \* |
| Puts arguments in the address (`?args=`) | They are shown and wait for Enter: a link cannot run a command by itself. Variables, patterns, pipes and redirections of a shell are not read. | Write the usual arguments in `terminal.args`, which run as the page opens. | Blocked on purpose \* |
| Has several programs in `bin` | A site has one program. `init` takes the one named like the package, or the first that `bare` runs, and names the others. | Make a site for each, each with its own folder and `orivon.json`, or one program with subcommands. | Can be fixed \* |
| Uses a full-screen program with a screen reader | What it draws is not given to a screen reader. The lines of a command and of a service are, by xterm.js. This was not tried with a screen reader. | Give the program a way to print plain lines, and set `terminal.kind` to `command`. | Can be fixed \* |

## Add-ons and their versions

The add-ons are linked into the program. `linked.json` lists them.

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Ships a native add-on of its own, or uses one that is not in `bare.wasm` | An add-on has to be linked into the program when it is built. The code that loads any other throws, and the build warns. | Build a program with more add-ons: a pack brings one, or `ORIVON_BARE_PROGRAM` names it. | Can be fixed \* |
| Loads a `.bare` file, or bundles one for a thread | The program opens no `.bare` file. | Use a linked add-on or a pack. | Can be fixed \* |
| Uses a package with a module for each system and none for WASIX (`bare-animation-frame`, `bare-pointer`, `bare-bluetooth`) | The build warns and goes on, and the code throws by the name of the package: `bare-animation-frame` and `bare-pointer` as they are required, `bare-bluetooth` when something of it is made. A worker has no screen, no pointer and no Bluetooth. | Draw and read the pointer in the page, and talk to the worker over its IPC connection. | Can be fixed |
| Depends on an older major version of an add-on | Only the ones whose own tests passed are taken: `bare-fs` 2 and 3, `bare-os` 2, `bare-performance` 1, `bare-pipe` 3, `bare-tty` 4, `sodium-native` 4, `bare-module` 5 and 6, `bare-signals` 3.0.2 and 4.2.0, `bare-subprocess` 5.2.3, `bare-tls` 3.2.1. The code that uses any other throws by its name, and the build warns. | Install the major version the warning names, or a version of the dependent that takes it. | Can be fixed |
| Depends on `bare-module` 5 or 6 | They run over version 7. What that has nothing for throws by name: `new Module()`, the options `conditions` and `extensions`, a protocol's `preresolve()`, `resolve()`, `addon()` and `asset()`, a module's `main`, `cache`, `imports`, `builtins`, `conditions` and `defaultType`. A folder is no asset, nothing is written in the resolutions an app gives, and `require()` of an ES module that awaits does not throw. | Use `bare-module` 7. | Can be fixed |
| Reads the message of a file error of `bare-fs` 2 or 3, or checks points with `sodium-native` 4 | The message of a file error also has its code and paths, and `crypto_core_ed25519_is_valid_point()` refuses one point more. | Compare the code of an error and leave its message alone. | Can be fixed |
| Uses another major version of an add-on in the page | The page has no such add-on: the code that uses it throws by name, and the build warns with both versions. | Install the major version the warning names. | Can be fixed |
| Uses `bare-xdiff`, `bare-zmq` or `bare-sqlite-vector` | They are not linked, for the licence of what they are made of. |  | Blocked on purpose |
| Uses `bare-bundle-compress`, `bare-bundle-lower` or `bare-bundle-obfuscate` | They are not linked, for their size. |  | Can be fixed |
| Packs an app in a worker with `bare-stow` or `bare-stow-transform-obfuscate` | They stop as they load: the add-ons that compress and obfuscate are not in the program. |  | Can be fixed |
| Changes pictures with `bare-vips` | It is not in the program: the code that loads it throws. | `OffscreenCanvas` in the page. | Can be fixed |
| Opens an address or a file with the system with `bare-open` | It is not in the program: the code that loads it throws. | Send the address to the page, which opens it with `window.open`. | Can be fixed |
| Opens office documents with `bare-collabora`, or edits programs with `bare-lief` | They are not in the program: the code that loads one throws. |  | Can be fixed |
| Opens SQLite through `sqlite3-native` | It is not in the program: the code that loads it throws. | `bare-sqlite`, which is in it. | Can be fixed |
| Calls a system of Apple, Windows or Android: `bare-app-kit`, `bare-ui-kit`, `bare-ui-kit-touch`, `bare-win-ui`, `bare-user32`, `bare-core-animation`, `bare-core-graphics`, `bare-core-text`, `bare-foundation`, `bare-uniform-type-identifiers`, `bare-ndk`, `bare-navigation-android`, `bare-wifi-android` | A page reaches none of them: the code that loads one throws. | Draw with the page. | Needs a change in Orivon \* |
| Opens a window or draws from a worker: `bare-gtk`, `bare-x11`, `bare-sdl` | A worker has no window of its own: the code that loads one throws. | Draw with the page. A C program with GTK, X11 or SDL runs by `orivon-sdk` itself. | Can be fixed |
| Opens a web view from a worker: `bare-web-kit`, `bare-web-kit-gtk` | There is no second web engine in a page. | In the page, an `iframe` for a page of your site or a `<webview>` for another site. | No way today \* |
| Uses Bluetooth from a worker: `bare-bluetooth`, `bare-bluetooth-android`, `bare-bluetooth-apple`, `bare-bluetooth-linux`, `bare-bluetooth-win32` | A worker has no Bluetooth. `bare-bluetooth` loads and throws when something of it is made. |  | Needs a change in Orivon \* |
| Makes a network card, loads a native library, adds a sandbox, presses keys for another program or installs a Windows package: `utun`, `dl-native`, `bare-sandbox`, `bare-x11-xtest`, `msix-manager`, `pear-runtime`, `pear-runtime-updater` | A page cannot do any of these. `pear-runtime` loads, and only its installer of Windows packages throws. |  | Blocked on purpose \* |
| Lists graphics cards with `bare-gpu-info` | The list is empty. |  | Blocked on purpose \* |

## The JavaScript engine

A worker runs on QuickJS.

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Uses WebAssembly inside a worker | QuickJS has no `WebAssembly`. |  | Can be fixed \* |
| Bundles or reads modules in a worker: `dependency-stream`, `drive-bundler`, `script-linker`, `sloppy-module-parser` | They stop as they load: they need WebAssembly. | Bundle before you publish, or in the page. | Can be fixed \* |
| Sends a WebAssembly value to a thread: `bare-structured-clone` | It throws: a worker has no WebAssembly values. |  | Can be fixed \* |
| Reads `bare-async-context` after an `await` | QuickJS does not carry the value across `await` or a promise. | Pass the value as an argument. | Can be fixed |
| Uses `bare-inspector` | QuickJS has no inspector. |  | Can be fixed |
| Compares `Bare.platform` or `Bare.arch` with a list of systems | They are `wasix` and `wasm32`. A list that lacks them takes the worker for unknown. |  | No way today \* |
| Names the system it runs on: `bundle-persist`, `pear-mobile` | They refuse a system named `wasix` as they load. |  | No way today \* |
| Measures with `bare-prom-client`, `hyper-instrument` | The part that imports `cluster` of Node stops. |  | Can be fixed |
| Logs with `hypertrace-logger` | The part that loads the add-on of `bare-path` 2 throws. |  | Can be fixed |
| Changes the user or looks one up: `bare-posix` | Another user cannot be set (`EPERM`), and a user or a group other than root answers `null`. |  | No way today |
| Reads `thread-stats` | It answers `Could not get thread stats`: the host says nothing of the threads of a program. |  | No way today \* |

## HyperDHT, Hyperswarm and UDP

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Binds a UDP port by number in the page, while another program holds it | The bind does not fail: it has answered before the browser opens the socket. The socket goes to another port a moment later, `socket.address()` follows, and only the console says so. |  | Needs a change in Orivon \* |
| Reads the port right after binding port 0 in the page | It can change a moment later, where another program holds the port that was picked. This is rare: 3 of 40 runs of a suite that opens about 60 sockets, on a computer with 19 such ports taken. | Read `socket.address()` each time you need the port. | Needs a change in Orivon \* |
| Runs HyperDHT in the page, and the person refuses the network | The bind does not throw. The console says it, and the socket emits `error` where somebody listens. HyperDHT does not listen, so to it the network has no peers: `ready()` resolves and `connect()` ends with `PEER_NOT_FOUND`. | Listen with `node.io.serverSocket.on('error', ...)`. | Needs a change in Orivon \* |
| Lists a few ports for HyperDHT | Each socket takes one port of the list. With one port HyperDHT does not start, and with fewer than 256 it has fewer tries to get through some routers. The build warns. |  | Blocked on purpose \* |
| Reads data of a HyperDHT connection in a plain page | It is a `Uint8Array` and no `Buffer`: a bundler gives the page the version of `b4a` for browsers. |  | Can be fixed \* |
| Brings two versions of `hyperdht` into one page | The first copy found stands in for every import of the name, so a package that brings another version runs over that one. Nothing says so. |  | Can be fixed |
| Counts on the promise of a callback before the next callback, in the page | The promises run when the task of the page ends, so the next callback of the same task comes first. |  | No way today \* |
| Sets two timers that are due together, in a page with HyperDHT whose tab is hidden | They run in one task, so the promises of the first run after the second. |  | Can be fixed |
| Clears timers while thousands wait, in a plain page with HyperDHT | Each clear walks every waiting timer: 13 microseconds with 1,000 waiting, 111 with 10,000. |  | Can be fixed |
| Probes the largest packet a route takes, in the page | A page cannot forbid that a packet is cut up on its way, so a probe that is too large may arrive in pieces and be taken for one that fits. |  | No way today \* |
| Lists the network cards in the page | `networkInterfaces()` lists one card with the addresses Orivon tells a site: no names, no hardware addresses and no tunnels, and only the loopback until the browser has answered. |  | Blocked on purpose \* |
| Joins a multicast group | Only the groups of the local network are joined, with the permission `net.udp.discovery` and Orivon 0.2.2 or later. Any other answers `ENODEV`. |  | Blocked on purpose \* |
| Writes on a `libudx` stream before its loop has run | A socket takes longer to open than on Linux, so the first round trip reads as 32 to 59 ms. No byte is lost. |  | Not looked into yet \* |
| Sends much data over `udx-native` | A worker sends about 25 MB a second, where native Bare sends 100 to 250. |  | Not looked into yet \* |

## sodium-native and the small add-ons

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Locks or protects memory with `sodium-native` | `sodium_mlock` and the `sodium_mprotect` calls answer yes and do nothing: the memory is neither kept from the disk nor protected. |  | No way today \* |
| Uses `mprotect-native` in the page | It throws by its name: the memory of a page cannot be protected. | Do it in a worker. | No way today \* |
| Asks for a password with `secure-prompt-native` | It works, and its guarded memory protects nothing. |  | No way today \* |
| Hashes a password with an `_async` call in the page | The call holds the page while it works: there is no other thread. | Hash in a worker. | Can be fixed \* |
| Hashes passwords with much memory in the page | What a hash took stays with the page until it is closed: a WebAssembly memory never becomes smaller. | Hash in a worker, whose memory goes when it ends. | No way today \* |
| Encrypts more than 4 GB in one call | One call takes at most 4 GB less 17 bytes, and eleven `*_MAX` constants are those of 32 bits. |  | No way today \* |
| Calls `quickbit-native`, `simdle-native`, `crc-native` or `rabin-native` many times on little data | A call takes one to four microseconds, whatever it does, so looking at one bit is slower than in JavaScript. A scan of a large field is about twenty times faster. | `quickbit-universal` uses JavaScript for single bits by itself. | Not looked into yet \* |

## Corestore, RocksDB and file locks in the page

A store in the page runs in a program of its own, which the site holds.

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Opens the first store of a page | The first open waits for the program to start: 1 to 4.5 seconds. |  | Can be fixed |
| Appends or reads blocks one at a time | Each call crosses to the program: a single get takes 4 times as long as in a worker, an append 1.3 times. | Append and read in batches, or keep the store in a worker. | Can be fixed |
| Ships a page that keeps a store and had no worker | The site gets about 11 MB more JavaScript, and `bare.wasm` (20 MB). |  | Can be fixed |
| Goes on after the program of the store has died | The program is not started again: every call fails with `EIO`. | Reload the page. | Can be fixed |
| Puts a database in a folder the person picked | The program sees the files of the site only. | Keep databases in the files of the site. | Not looked into yet |
| Copies a Corestore folder written in Orivon to a computer | Native Bare refuses the device file of the folder, which counts as made on another platform. Its databases can be read. | Move the data by replication, not by copying the folder. | Blocked on purpose |
| Makes a store in the page right as the program starts, then copies the folder | Such a store has no attribute in its device file, so the copy is not noticed as moved. |  | Can be fixed |
| Opens one folder from a page and a worker with an `orivon-shim` older than 0.17.1 | Corestore refuses the folder as moved: an older `orivon-shim` numbers a file differently in the page and in a program. The build warns. | Install an `orivon-sdk` that brings `orivon-shim` 0.17.1 or later. | Can be fixed |
| Locks a file in the page while a program started without `inPage` uses it | The program is not kept out. Workers and other tabs are. | Open a database from one side only. | Needs a change in Orivon \* |
| Takes a lock in a page that is not cross-origin isolated | `ENOTSUP`: a lock that answers in the call needs an isolated page. The plugin asks for it in the manifest. | Keep `"crossOriginIsolated": true`. | No way today \* |
| Calls `fsx.tryLock` as the first thing the page does, with nothing awaited before | It fails after 10 seconds: the thread that holds the locks of the page needs one turn of the page to start. Corestore and `device-file` wait for it. | Await anything first, or use `waitForLock`. | Can be fixed |
| Renames or deletes a file while a lock or an attribute call is on it | The call acts on the name: the locks and attributes of the page follow names and not open files. |  | Can be fixed |
| Calls `getAttrSync`, `setAttrSync`, `removeAttrSync`, `listAttrsSync`, `sparseSync`, `trimSync` or `swapSync` of `fs-native-extensions` in the page | They answer `ENOTSUP`: these forms work in a worker alone. | Use the form without `Sync`, or do it in a worker. | Can be fixed |
| Frees disk space with `fsx.trim` | The range reads as zeros and takes the same space, in a page and in a worker. |  | No way today \* |

## SQLite

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Asks `bare-sqlite` for a write-ahead log, or loads an extension | The journal stays `delete` unless one connection holds the database alone, and `loadExtension()` throws. |  | No way today |
| Lists the folder right after closing a database | A folder `<name>.lock` may still be listed: it is removed a moment after the last close. The database is whole. | Do not count on the list of the folder right after `close()`. | Can be fixed |

## Pictures, sound and video

| What you do | What you get | Instead | Can it be fixed |
|---|---|---|---|
| Writes a video as H.264 or HEVC | Neither is written, and both are read. The usual encoders are under the GPL, which these programs leave out. | Write VP9, VP8 or AV1, with Opus or AAC sound. `bare-media` writes VP9 with Opus. | Can be fixed |
| Writes a HEIC or AVIF picture | Both are read and not written. The published `bare-heif` writes none either. | Write WebP, JPEG or PNG. | Can be fixed |
| Opens a camera, a microphone or a speaker through `bare-ffmpeg` | `bare-ffmpeg` has no input or output devices in a tab. | Capture in the page with `getUserMedia` or `MediaRecorder`, and hand the bytes to the worker. | Can be fixed \* |
| Decodes or encodes pictures, sound or video | Without processor assembly or SIMD, decoding takes 2 to 9 times as long as in native Bare and encoding 2 to 30 times. In Orivon 0.2.2 on Linux a 720p H.264 clip of 4 seconds became WebM in 10 seconds, and a JPEG of 12 megapixels a small WebP in 1.3 seconds. | Make smaller sizes, and show progress. | No way today \* |
| Runs a worker that uses media | The process of the tab took up to 0.5 GB while a worker read seven pictures, one of 12 megapixels, and up to 0.7 GB while it turned a 720p clip of 4 seconds into WebM, against 0.3 GB for a worker with no media (Orivon 0.2.2, Linux). A phone or a computer with little memory may stop the tab, which was not tried. | Work on one file at a time. | Can be fixed |
| Ships a site whose worker loads a media add-on | The program is 30 MB for pictures (6 MB with brotli) and 58 MB with sound and video (13 MB), against 20 MB (4 MB). A visitor downloads it whole, once, whichever formats the app uses. | Import only the names used from `bare-media` (`import { image } from 'bare-media'`), so that an app with pictures gets the smaller program. | Can be fixed \* |
| Loads a media add-on in the code of the page, with no worker | The media add-ons are in the program of a worker or a server only. The code of a page has none. | Do the work in a Bare worker. | Can be fixed |
| Uses media in a site built with a pack (`orivon-bare-peartube`) or `ORIVON_BARE_PROGRAM` | The build chooses a media program only for the package's own `bare.wasm`. The program of a pack, or the file that `ORIVON_BARE_PROGRAM` names, is used as it is. | Build the program with both sets of add-ons and name it with `ORIVON_BARE_PROGRAM`. | Can be fixed |
| Builds an app that loads media for the first time | The first build needs the release page, or the file put beside `package.json`. A proxy that only `HTTPS_PROXY` names is not used. | Download the file the message names and put it beside `package.json`. | Can be fixed |
