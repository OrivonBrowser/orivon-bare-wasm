# Making a release

A GitHub release publishes the package. Set the version in `package.template.json`, merge that to `main`, and publish a GitHub release for the tag
`v<version>` on it. The pack in `packs/peartube/` is a package of its own, `orivon-bare-peartube`: its version is in its `package.json` and its tag is
`peartube-v<version>`. [`release.yml`](../.github/workflows/release.yml) checks that the tag names the version and is on `main`, runs CI on it, and publishes the
tarball CI made and tested, with provenance. Started by hand on a tag it does all but publish.

GitHub does not build the program: that takes well over an hour, and the program of a release is the one that was tested. [`program.json`](program.json) pins it, and
[`packs/peartube/program.json`](../packs/peartube/program.json) the pack's; `packaging/program.mjs` fetches it, checks its hashes and lays it out for `pack.mjs`. A release that changes the plugin alone keeps the pinned program.

**No npm token is stored.** npm takes a package because GitHub vouches for the workflow (npm's trusted publishing): the settings of each package on npm name
the repository `OrivonBrowser/orivon-bare-wasm`, in that very case, and the file `release.yml`. npm drops a new setting that has published nothing within
two days. A package's first version is sent by hand, from the tarball of its trial run, since npm has no settings for a package it
does not hold; its GitHub release then finds that version there and publishes nothing.

## Versions

| What | Where | Rule |
|---|---|---|
| The package | `package.template.json`, or `--version` | `0.MINOR.PATCH`: MINOR when the version of Bare or of a linked add-on changes, or the program needs a newer host; PATCH else |
| Bare | `deps.json`, repeated in `linked.json` and the manifest's `bare` | |
| Each add-on | `linked.json` | A site's build refuses another major of an add-on, so a release that drops one or changes its major is a MINOR |
| The SDK | `package.template.json`, `peerDependencies` | The oldest `orivon-sdk` whose plugin api and shim run it |
| The pack | `packs/peartube/package.json` | The same rules; `dependencies` names the `orivon-bare-wasm` whose plugin it needs, which is released first |

## Build a new program

Needed when `deps.json`, a patch, the C library or the build changed: a release stops while the program's sources are not the ones it was built from.
From a fresh clone of the commit that holds them, with no `src/`, `build/`, `dist/` or `tools/`: a source that is already in `src/` is not fetched again,
and the notices are read from those folders.

```bash
bash scripts/toolchain.sh
. scripts/env.sh
(. scripts/env.sh && bash libc/build.sh)      # it needs the compiler of the toolchain on PATH
export BW_SYSROOTS=$PWD/build/sysroots
scripts/build.sh
node page/fetch.mjs
page/toolchain.sh && page/build.sh && page/tests/suites.sh && page/tests/hyperdht.sh && node packaging/page.mjs && page/tests/storage-suites.sh
node --test tests/plugin/*.test.mjs
for t in m1-print m2-ipc m3-addons m4-corestore m5-replicate linked-version packages; do SHIM=<checkout of orivon-shim> tests/$t.sh || break; done
node packaging/needs.mjs --packages dist/packages && SHIM=<checkout of orivon-shim> DIST=$PWD/dist tests/old-majors.sh
SHIM=<checkout of orivon-shim> node packaging/pack.mjs --version <x.y.z>
SHIM=<checkout of orivon-shim> tests/package.sh
```

`page/` holds the add-ons of a page's own thread, which are programs of their own (`page/README.md`) with their own sources (`page/deps.json`), and the package carries them beside `bare.wasm`: the ones
of the pinned tarball. `page/toolchain.sh` pins their compiler, and every build of them gives the same bytes. `tests/package.sh` loads them out of the package, signs with one and runs a stream
over another.

`packaging/needs.mjs` lays out what the linked packages depend on, and stops where a new version of one asks for what `needs/package-lock.json` has not.
`tests/old-majors.sh` runs the old majors `plugin/majors.js` lets a worker have over the new program: one of `own` names the linked version it was tried with, and is not
taken with another until that is changed.

With `SHIM`, `pack.mjs` writes `linked.json` from what the program says is linked in (`bare.wasm --linked`).

The pack's program is made by the same build with `BW_MORE=$PWD/packs/peartube`, tested by the scripts of `packs/peartube/tests/`, and packed and proved with
`node packaging/pack.mjs --more packs/peartube` and `MORE=packs/peartube tests/package.sh`.

### The programs for pictures, sound and video

`bare-pictures.tar.gz` and `bare-media.tar.gz` are files of the package's release page, not of the package. The same build makes both programs with
`BW_MORE=$PWD/packs/media`, which also makes `bare.wasm`. It needs Meson and a `cargo` of the computer's own beside the rest. Test them
(`packs/media/README.md`), then

```bash
node packaging/media.mjs --release v<x.y.z>      # build/media/*.tar.gz, and their pins in packaging/program.json
```

Each file carries its own `THIRD-PARTY-NOTICES`, which names the exact source of every part under the LGPL. The release page says the same in words: the
tag holds the script that builds them (`packs/media/libraries.sh`), and `packs/media/README.md` says how to change one and build the program again.

Commit `packaging/program.json` before `pack.mjs`, which puts the pins into the package (`plugin/media.json`), and attach both files to the draft
release of that tag before it is published: a build fetches them by those addresses and refuses any other bytes.

## Hashes and what is kept

`pack.mjs` prints the sha256 of `bare.wasm` and of the tarball. `linked.json` carries the program's hash, and a site's build refuses a program that does not
match it. Two clean builds do not give the same bytes (what differs is named under the table below), so what is published holds the program that was tested, never a second build.

To hand a new program to a release, attach the tested tarball to a GitHub release of its own, tagged `program-<first 12 digits of the program's sha256>` on the
commit it was built from and marked as a pre-release (a tag that starts so publishes nothing), and pin it in `program.json`:

| Field | What it is |
|---|---|
| `tarball` | Where the tarball is downloaded from |
| `integrity` | `sha512-` and the base64 sha512 of the tarball |
| `sha256` | The sha256 of `bare.wasm` |
| `sources` | The full commit it was built from |

A later commit that was shown to give the same program may stand in `sources`: two clean builds of it differ from each other only in RocksDB's two stamps
(`rocksdb_build_git_sha`, `rocksdb_build_date`) and in the object of `db/db_impl/db_impl.cc`, which the compiler gives in either of two forms, and one of them linked with the
stamps and the form of the pinned program has the `sha256` above.

## Before a release with a new program

1. The tests above pass on the program that is packed.
2. Read what changed in `THIRD-PARTY-NOTICES` since the last release: a new part, a new licence, a new source offered under two.
3. The source of the release is public at the commit named: the notices say which files were modified by naming the patches, which a reader must be able to get.
