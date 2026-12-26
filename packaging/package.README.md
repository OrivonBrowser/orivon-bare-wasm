# orivon-bare-wasm

A Pear desktop app's Bare worker, or a server that runs under Bare, run as WebAssembly inside its web page in [Orivon](https://github.com/OrivonBrowser), with the site's own permissions and nothing more.
This package holds the program (`bare.wasm`: [Bare](https://github.com/holepunchto/bare) and the native add-ons Pear apps use, linked into one) and the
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
- Answers `bare-sidecar` and `pear-runtime` in your main process and page, so `new Sidecar(...)` and `PearRuntime.run(...)` start the worker in the page.
  `new PearRuntime()` throws: the updater, Corestore and Hyperswarm belong in the worker, and Orivon updates apps itself. `corestore` and `hyperswarm` required in the
  page throw when one is made.
- Asks, in the manifest, for the site's own private files (`fs`), `"crossOriginIsolated": true` and room for 512 sockets, and prints each. Where the worker's packages stand on Hyperswarm's UDP sockets (`udx-native`), it asks for those too: a port of its own, and any public address. Where they hold `multicast-dns`, it asks for port 5353 and for discovery on the local network. What `orivon.json` writes under `net.udp.bind`, `net.udp.send` or `net.udp.discovery` takes the place of what would be asked for that member. What else the worker reaches on the network, a web server for example, is yours to list.

## Which files are workers

- A file started by a written path, such as `PearRuntime.run(require.resolve('./workers/main.js'))`. In what your Electron main, preload and processes load,
  a file that uses Bare and is named by `require.resolve`, `import.meta.resolve` or `new URL(path, import.meta.url)` counts as started too.
- Else, any file that no other file of your project loads and that uses Bare as a program does: `Bare.IPC`, `Bare.argv`, `Bare.on`, `Bare.exit`, or a module
  that works only in Bare, such as `bare-fs` or a `bare:` one. A `bare-*` package that is plain JavaScript (`bare-rpc`, `bare-events`) says nothing. Tests,
  scripts, configs, Electron parts, what a package.json script runs with `node` or `bare` and a file that loads a packer (`bare-pack`, `bare-build`, ...) are
  left out.

The build prints what it took. A path worked out while the app runs is never guessed at. When the list is wrong, or a worker lives in a package below
`node_modules`, name the files in `orivon.json`; this is the one option:

```json
{ "plugins": { "orivon-bare-wasm": { "entries": ["workers/main.js"] } } }
```

## A server that runs under Bare

A project whose `npm start` runs one file with `bare`, a server that serves its own pages, is set up with `npx orivon-sdk init`, which writes it into
`orivon.json` as `"server": { "run": "bin/server.js", "with": "bare", "port": 8174 }`. This plugin then runs it in the page:

- `server.run` is the one worker, bundled with what it loads; nothing is guessed, and `"entries"` adds others.
- It runs with the arguments, the environment and the files that `server` names, in `/orivon/app`; what it writes by a relative path stays in the site's private files.
  A path worked out from `import.meta.url` or `__dirname` leads inside the bundle, which holds no file of `server.files`: read them from the working folder.
- The program is handed every file it starts with before it runs, so a file of `server.files` over 1 MiB is instead written into the site's files after
  the start, and kept for the next one. On a first visit, a read of it in the first moments may not find it. The build says which count.
- Where the server's packages hold `multicast-dns`, the site asks for UDP port 5353 and for discovery on the local network too.

## Native add-ons

The program holds the add-ons listed in `linked.json`, each at one version. A package installed at another version of the same major is taken from
`packages/` at the linked version, and the build says so in one line; another major stops the build
with its name. An add-on that is not linked is a warning: the worker runs, and the code that loads that add-on fails there. The program opens no
`.bare` file.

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
