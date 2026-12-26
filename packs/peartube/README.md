# orivon-bare-peartube: a pack for PearTube

`bare.wasm` with three of PearTube's native add-ons linked in, so that the app runs in a page as it is: `peartube-soulseek-bare`, `peartube-torrent-bare`
and `peartube-ubit-bare`, each at version 0.1.0. They wrap Rust libraries; the app's developer compiles nothing.

```bash
. scripts/env.sh        # with BW_SYSROOTS naming the C library of libc/build.sh
BW_MORE=$PWD/packs/peartube SHIM=<checkout of orivon-shim> scripts/build.sh      # packs/peartube/dist/
SHIM=... NATIVE_BARE=<a bare binary> packs/peartube/tests/addons.sh             # soulseek's and ubit's own JavaScript tests
SHIM=... NATIVE_BARE=... NATIVE_TORRENT=<the add-on built for this computer> packs/peartube/tests/torrent.sh
SHIM=... NATIVE_BARE=... packs/peartube/tests/lifecycle.sh                      # close, two clients, exit with work in flight
SHIM=... packs/peartube/tests/rust.sh                                           # the libraries' own Rust tests, after a build
```

The build needs a `cargo` of the computer's own (the pinned toolchain has none), `git`, and the network.

| File | What it is |
|---|---|
| `package.json`, `plugin.js`, `package.README.md` | The npm package `orivon-bare-peartube`, as `node packaging/pack.mjs --more packs/peartube` packs it with `dist/` |
| `program.json` | The built program a release ships, by its hashes (`packaging/RELEASE.md`) |
| `addons.json`, `deps.json` | The add-ons, their sources, the libraries, the Rust toolchain and the patched crates, all pinned |
| `addons/` | An add-on that lives in a folder of a larger repository |
| `libraries.sh` | Makes `libpeartube_libs.a`: the three Rust libraries as one crate, so that std and what they share are in the program once. `BW_LOCK=new` resolves `locks/peartube-libs.lock` anew |
| `toolchain.sh` | wasix-org's Rust 1.97, with std's source and `patches/rust/` (std is built from it) |
| `patches/` | One folder for each source that is changed. `rust/`, `mio/`, `getrandom/`, `parking_lot_core/` teach a source that WASIX is there; the add-ons' link their static variant |
| `notices.mjs` | The licences of the crates that have an object in the archive |

## What the patches fix

Without them the libraries build and then fail when run:

- **std** answered `local_addr()` with what `bind` was given (port 0 for an ephemeral one), and read the ports the host hands back byte-swapped.
- **mio** made sockets that block, so one read held up a whole tokio thread; its `connect` failed with `EINPROGRESS`.
- **parking_lot_core** took the parker of a `wasm` with no threads, which panics at the first contended lock.

## What differs from a native build

- A Rust panic ends the whole program (`panic = abort`): natively a panic in one task or thread ends that task alone.
- ubit's archive is built with cargo's release profile, not the crate's own (`opt-level = "z"`, thin LTO).
- `tokio` 1.47.0, `mio` 1.0.3 and `socket2` 0.6.0 (the forks of wasix-org) where the sources' lock files name later ones.
- `peartube-soulseek` and `peartube-soulseek-bare` declare MIT and hold no licence text: `patches/` adds the standard one, with no copyright holder.

## Tests

`tests/rust.sh` runs `ffmpeg` and `ffprobe` of the computer through a stand-in (`tests/ffmpeg/`), as ubit's tests make their media with them.
The ignored tests are those that need an account or a site on the public network. The torrent add-on publishes no Linux prebuild: build it with
`bare-make` for the comparison.
