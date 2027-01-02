# orivon-bare-wasm

Builds [Bare](https://github.com/holepunchto/bare) and 69 native add-ons that Pear apps use into one WebAssembly program, `dist/bare.wasm`, for Orivon's
WASIX host. A site ships the file; the app's worker runs in it with the site's own permissions and nothing more. The npm package made from it,
`orivon-bare-wasm`, is also the `orivon-sdk` plugin that finds an app's workers, or the server it runs under Bare, and puts them in the site.
Another package may bring a program with more add-ons and use the same plugin (`packaging/package.README.md`).

Pictures, sound and video are two more programs, `bare-pictures.wasm` and `bare-media.wasm`, which a build takes from the release page for an app that loads such
an add-on (`packs/media/`). **H.264, HEVC and AAC are covered by patents in some countries.** These programs decode H.264 and HEVC and encode and decode AAC, with
FFmpeg's and libde265's own code and no licence from a patent pool. Whoever publishes a site that does so decides what that asks of them where they and their
visitors are; the licences of the code give no patent licence for these formats.

The engine is QuickJS through `libqjs`. Add-ons are linked in: Bare registers static add-ons by itself. No source is edited to behave differently: a patch
only teaches it that WASIX exists, and each add-on's own test suite is the judge.
What a program, an app or a package gets less of in a tab than in native Bare, and what to do instead, is in [docs/limits.md](docs/limits.md).

| Path | What it is |
|---|---|
| `deps.json` | Every source, with its full commit |
| `patches/<source>/NNNN-*.patch` | What is changed in it, applied in order |
| `libc/` | The C library: patches on `wasix-libc`, its build, a C test for each change |
| `bare/` | The program itself: the CMake toolchain and target, the list of what is linked in |
| `scripts/` | `toolchain.sh` (the pinned compiler), `env.sh` (source it), `fetch.mjs <name>` (a source with its patches, into `src/`), `build.sh <target>`, `run.sh <program.wasm>` |
| `tests/` | One script for each step of what "it works" means; each prints PASS or FAIL |
| `packs/<name>/` | A pack: a second program with more add-ons, and the npm package that brings it (`bare/README.md`). `packs/peartube/` is `orivon-bare-peartube`, `packs/media/` the programs for pictures, sound and video that the plugin fetches |
| `plugin/` | The `orivon-sdk` plugin (`index.js`) and what it puts in the page (`runtime/`), the add-ons of a page's own thread among them where no worker has them |
| `page/` | `udx-native`, `sodium-native`, `quickbit-native`, `simdle-native`, `crc-native` and `rabin-native` as small programs for a page's own thread, and the script that gives a page `rocksdb-native` and `fs-native-extensions` |
| `needs/` of the npm package | The JavaScript the linked add-ons depend on, made by `packaging/needs.mjs` from `packaging/needs/package-lock.json` |
| `packaging/` | The npm package made from `dist/` and `plugin/`, with the licence texts of everything that is linked in, and how a release is made |
| `INTERFACES.md` | What this repository, the host and the page agree on |

```bash
bash scripts/toolchain.sh
. scripts/env.sh
node scripts/fetch.mjs libuv libutf
SHIM=<checkout of orivon-shim> scripts/run.sh dist/bare.wasm app.js
```

`src/`, `build/`, `dist/` and `tools/` are never committed.

## Licence

What this project wrote is MIT (`LICENSE`): the patches' own additions, `bare/`, `packaging/`, `plugin/`, `scripts/`, `tests/` and the files of `libc/orivon`
except the headers below. A patch applies to a source that keeps its own licence, and every source built into the program keeps its own; a release's
`THIRD-PARTY-NOTICES` lists them. The programs for media hold parts under the LGPL (libexif, libheif, libde265, GPAC, FFmpeg): their exact sources are
named there, this repository holds the script that builds them, and `packs/media/README.md` says how to change one and build again. The headers in `libc/orivon/uapi/include` are Linux's user-space headers, under the licence each file names (the `LICENSE`
there).
