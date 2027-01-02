# orivon-bare-wasm

A Pear desktop app's Bare worker, a server that runs under Bare, or a Bare program of the terminal, run as WebAssembly inside its web page in [Orivon](https://github.com/OrivonBrowser), with the site's own permissions and nothing more.
An app that runs HyperDHT itself, in its Electron main process or its page, runs there as it is, with no worker.
This package holds the program (`bare.wasm`: [Bare](https://github.com/holepunchto/bare) and 69 native add-ons that Pear apps use, linked into one) and the
plugin of `orivon-sdk` that puts it in your site.

## Three commands

In your app's folder:

```bash
npm install --save-dev orivon-sdk orivon-bare-wasm
npx orivon-sdk start
npx orivon-sdk build
```

The plugin is found because your package.json lists this package; there is nothing to configure and nothing to import.

## What it does

- Finds your workers and bundles each of them, with `bare.wasm`, into the site's `orivon-plugins/orivon-bare-wasm/` folder.
- Answers `bare-sidecar`, `pear-runtime` and `pear-run` in your main process and page, so `new Sidecar(...)`, `PearRuntime.run(...)` and `run(path)` start the worker in
  the page, and so does `child_process.spawn('bare', [path])` (with `orivon-sdk` 0.5.0 or later). `new PearRuntime()` throws: the updater and what it holds
  belong to Orivon, which updates apps itself. A Corestore works in the page's own code ("Corestore in the page itself", below). `hyperswarm` required in a page whose
  worker has the sockets throws when one is made, and so does an add-on a page cannot have (`mprotect-native`), by its name.
- Asks, in the manifest, for the site's own private files (`fs`), `"crossOriginIsolated": true` and room for 512 sockets, and prints each. Where the worker's packages stand on Hyperswarm's UDP sockets (`udx-native`), it asks for those too: a port of its own, any public address, and the devices of the person's own network, where a peer may be (`sendLan`). Where they hold `multicast-dns`, it asks for port 5353 and for discovery on the local network. What `orivon.json` writes under `net.udp.bind`, `net.udp.send`, `net.udp.sendLan` or `net.udp.discovery` takes the place of what would be asked for that member: `"sendLan": []` asks for no device of the person's network, and neither does a `send` list of your own. Orivon knows `sendLan` from 0.2.0 on, and an older one refuses a manifest that holds it, an empty one too.
- Asks for the servers your worker's own files connect to and the ports they open over TCP, where the call of `bare-fetch`, `bare-http1`, `bare-https`, `bare-ws`,
  `bare-net`, `bare-tcp` or `bare-tls` writes them: `fetch('https://api.example.com/v1')` asks for `net.tcp.connect` to `api.example.com:443`, as the worker makes the
  TLS connection itself. An address that only the running code knows is a warning with its line, packages that may open connections are named in one line, and both say
  what to write in `orivon.json`; so does a UDP socket of its own (`bare-dgram`). What you write there under `net.tcp.connect` or `net.tcp.listen` is your answer: nothing is added and nothing said.

## Which files are workers

- A file started by a written path, such as `PearRuntime.run(require.resolve('./workers/main.js'))`. In what your Electron main, preload and processes load,
  a file that uses Bare and is named by `require.resolve`, `import.meta.resolve` or `new URL(path, import.meta.url)` counts as started too.
- Else, any file that no other file of your project loads and that uses Bare as a program does: `Bare.IPC`, `Bare.argv`, `Bare.on`, `Bare.exit`, or a module
  that works only in Bare, such as `bare-fs` or a `bare:` one. A `bare-*` package that is plain JavaScript (`bare-rpc`, `bare-events`) says nothing. Tests,
  scripts, configs, Electron parts, what a package.json script runs with `node` or `bare` and a file that loads a packer (`bare-pack`, `bare-build`, ...) are
  left out.

`worker_threads`, `bare-worker` and `utilityProcess` run Node's JavaScript in a page's main process, and start no Bare worker: the build says so, with the line.

The build prints what it took. A path worked out while the app runs is never guessed at. When the list is wrong, or a worker lives in a package below
`node_modules`, name the files in `orivon.json`; this is the one option:

```json
{ "plugins": { "orivon-bare-wasm": { "entries": ["workers/main.js"] } } }
```

## HyperDHT in the page itself

An app whose own code loads `hyperdht`, `hyperswarm` or anything else that stands on `udx-native` and `sodium-native`, in its Electron main process, its
preload or its page, and that starts no Bare worker with them, needs no change, and a plain page with `import DHT from 'hyperdht'` needs no configuration: the two add-ons run as WebAssembly on the page's own thread. So do
`quickbit-native`, `simdle-native`, `crc-native` and `rabin-native`, where the app loads them. The site then holds those small files and no `bare.wasm`, asks for the same UDP as a worker's would, and needs neither `"crossOriginIsolated"` nor `fs`. Where a worker has
the sockets they stay there, `new Hyperswarm()` in the page throws, and the page still has the others. Each package's JavaScript is taken from here at the version its program is built from,
and the build says which version that took the place of; with another major version installed the page has no such add-on, and the build warns (`sodium-native` 4 is taken as 5).

A hidden tab's timers run once a minute, and peers hang up on a connection that says nothing for so long. So in a page that has the sockets, a small Worker
(`page-clock.js`) keeps the time of `setTimeout` and `setInterval` while the tab is hidden, as an Electron main process has it.

What such an app does not get in a page:

- **A bind that fails in the call.** `socket.bind()` answers before the browser has opened the socket. (A port the site's own sockets hold is `EADDRINUSE` in the call.)
  - *The port is another program's:* the socket goes to another one a moment later, `socket.address()` follows, and the console says so for a port you named. A port
    read right after `bind()` can so change, rarely for `bind(0)`. HyperDHT reads it each time it needs it.
  - *The person, or `orivon.json`, does not allow it:* nothing is thrown. The console says `no socket on port ...`, and the socket emits `error` with the code `EACCES`
    where somebody listens for it, as in `node.io.serverSocket.on('error', ...)`. To HyperDHT it is a network with no peers: `ready()` resolves and `connect()` ends with
    `PEER_NOT_FOUND`. The same happens when the person takes the permission back while the site is open.
- **Many sockets on few ports.** Each socket takes a port of `net.udp.bind`. HyperDHT opens two, and up to 256 for a moment to get through some routers; the build
  warns of a shorter list.
- **Memory that is locked or protected.** `sodium_mlock` and `sodium_mprotect_*` answer yes and do nothing: a browser has no way to.
- **Password hashes beside the page.** `crypto_pwhash_async` and the other `_async` calls hold the page while they work, and the memory they took stays with it.
- **The network cards' names and the addresses of tunnels**: `networkInterfaces()` lists what Orivon tells a site.
- **A `Buffer` from a connection of a plain page**: a bundler gives a site that is no Electron app the browser's `b4a`, so data comes as a `Uint8Array`.
- **Two versions of `hyperdht`**: where the app and a package of it bring one each, the first that is found stands for both in the page, and the build does not say so.

## Corestore in the page itself

An app whose own code loads `corestore`, `hypercore`, `hyperbee`, `hyperdrive` or anything else that stands on `rocksdb-native` and `fs-native-extensions`, and that
needs no worker for it, runs as it is: both add-ons are those of `bare.wasm`, which the site then holds (about 20 MB, and 0.3 MB of `storage.bundle`), started at the
first call. A database lives in the site's private files, and the same folder can be used by the page and by a worker, one at a time: each is kept out while the other
holds it. It needs `"crossOriginIsolated"` and `fs` (the build asks for them). Sharing a folder between the page and a worker needs `orivon-shim` 0.17.1 or later, which
comes with `orivon-sdk` 0.12.0. With an older one the build warns: that shim numbers a file differently from the program, and Corestore refuses the folder as moved.

What such an app does not get in a page:

- `getAttrSync`, `setAttrSync`, `removeAttrSync`, `listAttrsSync`, `trimSync` and `swapSync` of `fs-native-extensions` are refused with `ENOTSUP`, and `trim` writes zeros
  and frees no disk space.
- Each call crosses to the program, about a millisecond more than in a worker: a single get is four times as slow, appending one block at a time 1.3 times. Appending in
  blocks is near the worker's speed. The first open waits for the program: 1 to 4.5 s, against 1 s in a worker.
- `fs.watch`, rename and delete of a file a lock or attribute call is on act on its name, not the open file.
- If the program dies, calls in flight and later ones fail with `EIO`, and it is not started again before a reload.
- A lock of the page does not keep out a program started without `inPage`; workers and other tabs are kept out.
- A store a page or worker made is refused by native Bare on a computer, which is another platform; its database files are read.
- A folder the person picked cannot hold a database.
- `process.platform` reads `wasix` while `device-file` loads.
- A lock of your own (`fsx.tryLock`) asked as the very first thing a page does, with nothing awaited before it, fails after 10 s: the thread that holds the locks has had no
  turn to start. Corestore and `device-file` wait for it.

## A server that runs under Bare

A project whose `npm start` runs one file with `bare`, a server that serves its own pages, is set up with `npx orivon-sdk init`, which writes it into
`orivon.json` as `"server": { "run": "bin/server.js", "with": "bare", "port": 8174 }`. This plugin then runs it in the page:

- `server.run` is the one worker, bundled with what it loads; nothing is guessed, and `"entries"` adds others.
- It runs with the arguments, the environment and the files that `server` names, in `/orivon/app`; what it writes by a relative path stays in the site's private files.
  A path worked out from `import.meta.url` or `__dirname` leads inside the bundle, which holds no file of `server.files`: read them from the working folder.
- The program is handed every file it starts with before it runs, so a file of `server.files` over 1 MiB is instead written into the site's files after
  the start, and kept for the next one. On a first visit, a read of it in the first moments may not find it. The build says which count.
- Where the server's packages hold `multicast-dns`, the site asks for UDP port 5353 and for discovery on the local network too.

## A program of the terminal

A command, a full-screen program or a service that `npm start` or `bin` runs with `bare`, and that serves no pages, is set up with `npx orivon-sdk init`
(`orivon-sdk` 0.12.0 or later), which writes it into `orivon.json` as `"terminal": { "run": "bin.mjs", "with": "bare", "kind": "command" }`. The page is a
terminal with the program in it, and the SDK's page on it says what it does. Here:

- `terminal.run` is the one worker, bundled with what it loads and starts by a written path, and run as a server is (above), with a terminal as its stdin,
  stdout and stderr: `bare-tty` finds one, its size follows the tab, and Ctrl+C is a `SIGINT`.
- `Bare.argv[0]` is `bare`, and `Bare.argv[1]` the bundle of the file, which ends in `.bundle`.
- `bare-daemon` starts nothing: a program in a tab ends with it. The build warns, the program runs, and `daemon.spawn()` throws, saying so.

## Native add-ons

The program holds the add-ons listed in `linked.json`, each at one version. A package installed at another version of the same major is taken from
`packages/` at the linked version, and the build says so in one line. What that version needs and your app does not have comes with it, from `needs/`.

An older major is taken only where that version's own tests passed here. `bare-fs` 2 and 3, `bare-os` 2, `bare-performance` 1, `bare-pipe` 3, `bare-tty` 4 and
`sodium-native` 4 become the linked version; `bare-signals` 3.0.2 and 4.2.0, `bare-subprocess` 5.2.3 and `bare-tls` 3.2.1 run as they are; `bare-module` 5 and 6 are
answered over version 7. Any other is a warning: the worker runs, and the code that uses the add-on throws by its name. An add-on that is not linked is a warning too,
and fails where the code loads it. The program opens no `.bare` file.
Three add-ons of Holepunch are not linked for the licence of what they are made of (`bare-xdiff`, `bare-zmq`, `bare-sqlite-vector`), and three for their size
(`bare-bundle-compress`, `bare-bundle-lower`, `bare-bundle-obfuscate`).

What an app sees of an old major:

- `bare-fs`: an error's message also has its code and paths. `sodium-native`: one more point of the curve is refused, as libsodium does now.
- `bare-module` 5 and 6: `new Module()`, the options `conditions` and `extensions`, a protocol's `preresolve`, `resolve`, `addon` and `asset`, and a module's `main`,
  `cache`, `imports`, `builtins`, `conditions` and `defaultType` throw by name. A folder is no asset, the resolutions an app gives are not written to, and `require()` of
  an ES module that awaits does not throw.

## Pictures, sound and video

`bare.wasm` holds no add-on for media. An app that loads one gets, with nothing to install or write, a program of the release that has it:

| The app loads | The site gets | It holds |
|---|---|---|
| `bare-jpeg`, `bare-png`, `bare-webp`, `bare-gif`, `bare-bmp`, `bare-ico`, `bare-image-resample`, `bare-tiff`, `bare-exif`, `bare-svg`, `bare-heif`, `bare-gpac`, or `bare-media` for pictures | `bare-pictures.wasm` | everything of `bare.wasm` and every picture add-on |
| `bare-ffmpeg`, or `bare-media` for sound or video | `bare-media.wasm` | that and `bare-ffmpeg` |

`bare-media` counts as pictures alone only where every load of it names what it takes, as `import { image } from 'bare-media'` does, and none of the names
is `video`, `audio` or `importFFmpeg`. Anything else gets `bare-media.wasm`.

The two programs are too large to travel in this package. The first build that needs one fetches it from the release page, checks its sha256, and keeps it
in a folder of the computer's cache (`ORIVON_BARE_CACHE` names another). A visitor of the site never fetches it from there: it is a file of the site, as
`bare.wasm` is. Without a network, download `bare-pictures.tar.gz` or `bare-media.tar.gz` yourself and put it beside the project's `package.json`, where
it is taken before a download. A download does not go through a proxy that only `HTTPS_PROXY` names: put the file beside `package.json` there. A program that no
build used for 60 days leaves the cache at the next download.

Nothing here encodes H.264 or HEVC, both are decoded, and no HEIC or AVIF is written. `bare-ffmpeg` has no camera, microphone or speaker. Decoding and
encoding take several times as long as in native Bare. FFmpeg, GPAC, libheif, libde265 and libexif are under the LGPL: the site's
`THIRD-PARTY-NOTICES` names the exact source of each and the script that builds them. **H.264, HEVC and AAC are covered by patents in some countries.** These programs decode them (and encode AAC) with no licence from a patent pool; whoever
publishes a site that does so decides what that asks of them. To change an LGPL library and build the program again, see `packs/media/README.md` of
https://github.com/OrivonBrowser/orivon-bare-wasm.

## A package made for other systems

Where a package's `imports` or `exports` name a file for each system and none for WASIX, the build warns and goes on, and the code that uses it throws by the package's
name: at its first use, or where it is required if that is inside a `try`. `Bare.platform` stays `wasix`.

## A pack: a program with more add-ons

Another package can bring a `bare.wasm` with more add-ons linked into it. It is a `package.json`, `bare.wasm`, `linked.json`, `packages/`,
`THIRD-PARTY-NOTICES` and a plugin module:

```js
import { createPlugin } from 'orivon-bare-wasm/plugin'
export default createPlugin({ name: 'my-pack', program: new URL('.', import.meta.url) })
```

`links`, beside `program`, names links the app's own install script makes in `node_modules` (`{ events: 'bare-events' }`): npm runs that script for a plain
`npm install` alone, and removes the links when a package is added, so the bundle follows them whether they are there or not.

Its `package.json` has `"type": "module"`, `"orivon": { "plugin": "./plugin.js" }` (the path of that module), and `orivon-bare-wasm` among its
`dependencies`. It goes by its own name in the site's folder, in the messages and in `"plugins"` of `orivon.json`. A project that lists a pack and this
package gets the pack alone, with a line that says so. A warning about an add-on the program lacks names the pack that holds it, where one is known
(`plugin/packs.js`): `orivon-bare-peartube` holds `peartube-ubit-bare`, `peartube-soulseek-bare` and `peartube-torrent-bare`.

## What a worker sees

`Bare.platform` is `wasix` and `Bare.arch` is `wasm32`. Where the host has no answer a call says so (`ENOSYS`, `ENOTSUP`); it does not guess.

## Who builds the program

`ORIVON_BARE_PROGRAM` names another `bare.wasm`, read with `linked.json`, `packages/` and `THIRD-PARTY-NOTICES` beside it.

## Licence

The plugin and the runtime modules are MIT (`LICENSE`). `bare.wasm` and `packages/` hold other projects' code, each under its own licence, which
`THIRD-PARTY-NOTICES` lists with the texts.
