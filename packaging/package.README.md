# orivon-bare-wasm

A Pear desktop app's Bare worker, run as WebAssembly inside its web page in [Orivon](https://github.com/OrivonBrowser), with the site's own permissions and nothing more.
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
- Asks, in the manifest, for the site's own private files (`fs`), `"crossOriginIsolated": true` and room for 512 sockets, and prints each. Where the worker's packages stand on Hyperswarm's UDP sockets (`udx-native`), it asks for those too: a port of its own, and any public address. What `orivon.json` writes under `net.udp.bind` or `net.udp.send` takes the place of that. What else the worker reaches on the network, a web server for example, is yours to list.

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

## Native add-ons

The program holds the add-ons listed in `linked.json`, each at one version. A package installed at another version of the same major is taken from
`packages/` at the linked version, and the build says so; another major stops the build
with its name. An add-on that is not linked is a warning: the worker runs, and the code that loads that add-on fails there. The program opens no
`.bare` file.

## What a worker sees

`Bare.platform` is `wasix` and `Bare.arch` is `wasm32`. Where the host has no answer a call says so (`ENOSYS`, `ENOTSUP`); it does not guess.

## Who builds the program

`ORIVON_BARE_PROGRAM` names another `bare.wasm`, read with `linked.json`, `packages/` and `THIRD-PARTY-NOTICES` beside it.

## Licence

The plugin and the runtime modules are MIT (`LICENSE`). `bare.wasm` and `packages/` hold other projects' code, each under its own licence, which
`THIRD-PARTY-NOTICES` lists with the texts.
