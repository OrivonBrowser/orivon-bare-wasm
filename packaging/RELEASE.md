# Making a release

A release is the tarball that `packaging/pack.mjs` writes, published by a person. Nothing in this repository publishes.

## Versions

| What | Where | Rule |
|---|---|---|
| The package | `package.template.json`, or `--version` | `0.MINOR.PATCH`: MINOR when the version of Bare or of a linked add-on changes, or the program needs a newer host; PATCH else |
| Bare | `deps.json`, repeated in `linked.json` and the manifest's `bare` | |
| Each add-on | `linked.json` | A site's build refuses another major of an add-on, so a release that drops one or changes its major is a MINOR |
| The SDK | `package.template.json`, `peerDependencies` | The oldest `orivon-sdk` whose plugin api and shim run it |

## Build from clean

From a fresh clone of the commit to be released, with no `src/`, `build/`, `dist/` or `tools/`: a source that is already in `src/` is not fetched again,
and the notices are read from those folders.

```bash
bash scripts/toolchain.sh
bash libc/build.sh
export BW_SYSROOTS=$PWD/build/sysroots
scripts/build.sh
node --test tests/plugin/*.test.mjs
for t in m1-print m2-ipc m3-addons m4-corestore m5-replicate linked-version packages; do SHIM=<checkout of orivon-shim> tests/$t.sh || break; done
SHIM=<checkout of orivon-shim> node packaging/pack.mjs --version <x.y.z>
SHIM=<checkout of orivon-shim> tests/package.sh
```

With `SHIM`, `pack.mjs` writes `linked.json` from what the program says is linked in (`bare.wasm --linked`).

## Hashes and what is kept

`pack.mjs` prints the sha256 of `bare.wasm` and of the tarball. Keep both in the release's notes, with the commit; `linked.json` carries the program's
hash, and a site's build refuses a program that does not match it. That two clean builds give the same bytes has not been shown, so the published tarball is
the one that was tested, never a second build.

## Before publishing

1. The tests above pass on the program that is packed.
2. Read what changed in `THIRD-PARTY-NOTICES` since the last release: a new part, a new licence, a new source offered under two.
3. The source of the release is public at the commit named: the notices say which files were modified by naming the patches, which a reader must be able to get.

## Before the first release

- The name `orivon-bare-wasm` reserved on npm.
- The `orivon-sdk` version the package asks for (`>=0.2.0`) published.

## Who publishes

The owner of the package on npm, from the tested tarball: `npm publish <tarball> --access public`, with provenance where it is built by a public workflow.
