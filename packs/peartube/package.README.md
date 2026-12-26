# orivon-bare-peartube

[PearTube](https://github.com/ayooooo123/peartube) as a website in [Orivon](https://github.com/OrivonBrowser): its server runs as WebAssembly inside
the page, with the site's own permissions and nothing more. In a checkout of PearTube:

```bash
npm install --save-dev orivon-sdk orivon-bare-peartube
npx orivon-sdk init
npx orivon-sdk start
npx orivon-sdk build
```

It is [orivon-bare-wasm](https://www.npmjs.com/package/orivon-bare-wasm) with three more native add-ons linked into the program:
`peartube-ubit-bare`, `peartube-soulseek-bare` and `peartube-torrent-bare`, each at the version `linked.json` lists. Everything its README says of a server that
runs under Bare is so here. In `"plugins"` of `orivon.json` it goes by its own name. No other package is needed for them: nothing is compiled in your project.

## What differs from PearTube on a computer

- A fault in one of the three add-ons (a Rust panic) ends the whole server, which natively ends one task. The page then offers to start it again.
- Memory cannot be made unreadable in WebAssembly: `mprotect-native` keeps its states and zeroes what is freed, and `locked` is false.
- No other program can be started, so what PearTube does through `ffmpeg` or a browser of the computer is not there.

## Licence

The plugin is MIT (`LICENSE`). `bare.wasm` and `packages/` hold other projects' code, each under its own licence, which `THIRD-PARTY-NOTICES` lists with
the texts. The program is built from [`packs/peartube`](https://github.com/OrivonBrowser/orivon-bare-wasm/tree/main/packs/peartube).
