# Making a release

A GitHub release publishes the package. Set the version in `package.template.json`, merge that to `main`, and publish a GitHub release for the tag
`v<version>` on it: [`release.yml`](../.github/workflows/release.yml) checks that the tag names the version and is on `main`, runs CI on it, and publishes the
tarball CI made and tested, with provenance. Started by hand with a tag it does all but publish.

GitHub does not build the program: that takes well over an hour, and the program of a release is the one that was tested. [`program.json`](program.json) pins it, and
`packaging/program.mjs` fetches it, checks its hashes and lays it out for `pack.mjs`. A release that changes the plugin alone keeps the pinned program.

**No npm token is stored.** npm takes the package because GitHub vouches for the workflow (npm's trusted publishing): the package's settings on npm name
the repository `OrivonBrowser/orivon-bare-wasm`, in that very case, and the file `release.yml`. npm drops a new setting that has published nothing within
two days.

## Versions

| What | Where | Rule |
|---|---|---|
| The package | `package.template.json`, or `--version` | `0.MINOR.PATCH`: MINOR when the version of Bare or of a linked add-on changes, or the program needs a newer host; PATCH else |
| Bare | `deps.json`, repeated in `linked.json` and the manifest's `bare` | |
| Each add-on | `linked.json` | A site's build refuses another major of an add-on, so a release that drops one or changes its major is a MINOR |
| The SDK | `package.template.json`, `peerDependencies` | The oldest `orivon-sdk` whose plugin api and shim run it |

## Build a new program

Needed when `deps.json`, a patch, the C library or the build changed: a release stops while the program's sources are not the ones it was built from.
From a fresh clone of the commit that holds them, with no `src/`, `build/`, `dist/` or `tools/`: a source that is already in `src/` is not fetched again,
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

`pack.mjs` prints the sha256 of `bare.wasm` and of the tarball. `linked.json` carries the program's hash, and a site's build refuses a program that does not
match it. That two clean builds give the same bytes has not been shown, so what is published holds the program that was tested, never a second build.

To hand a new program to a release, attach the tested tarball to a GitHub release of its own, tagged `program-<first 12 digits of the program's sha256>` on the
commit it was built from and marked as a pre-release (a tag that starts so publishes nothing), and pin it in `program.json`:

| Field | What it is |
|---|---|
| `tarball` | Where the tarball is downloaded from |
| `integrity` | `sha512-` and the base64 sha512 of the tarball |
| `sha256` | The sha256 of `bare.wasm` |
| `sources` | The full commit it was built from |

## Before a release with a new program

1. The tests above pass on the program that is packed.
2. Read what changed in `THIRD-PARTY-NOTICES` since the last release: a new part, a new licence, a new source offered under two.
3. The source of the release is public at the commit named: the notices say which files were modified by naming the patches, which a reader must be able to get.
