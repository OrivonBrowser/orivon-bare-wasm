# The npm package

`node packaging/pack.mjs` makes `orivon-bare-wasm` as a tarball in `build/package/` from `dist/`, `src/` and `plugin/`, and from what `page.mjs` and `needs.mjs` lay out; `tests/package.sh` installs it in an empty
folder, loads the plugin and runs a program from it. A GitHub release publishes it; `RELEASE.md` says how one is made.
`--more packs/<name>` makes the package of a pack instead, from that folder's `package.json`, `plugin.js`, `package.README.md` and `dist/`.

| File | What it is |
|---|---|
| `pack.mjs` | Checks that `bare.wasm`, `linked.json` and `packages/` belong together, gathers the notices, lays the package out with `plugin/` and `LICENSE`, and packs it |
| `program.json`, `program.mjs` | The built program a release ships, by its hashes, and what fetches it and lays it out as `dist/` holds it |
| `needs/`, `needs.mjs` | What the linked packages depend on and is no add-on itself: a manifest with its lock file, and what fetches it, checks the ranges and lays it out with its licences |
| `page.mjs` | Lays out the add-ons of a page's own thread (`../page/`) with their JavaScript, the script of the storage add-ons and the licences of both |
| `notices.mjs` | `THIRD-PARTY-NOTICES`, read from the sources. It stops at a part with no licence text, an unknown text, a licence that may not be shipped, a source not at its pin or a bundled package it cannot find |
| `parts.json` | What the sources cannot say: the parts of the toolchain, what is left out of a source and why, the choice taken where a source offers two licences, and where a source in the public domain says so |
| `texts/` | The licence texts the pinned toolchain's archive does not carry: LLVM's (from `wasix-org/llvm-project` at the tag of `scripts/toolchain.sh`) and Unicode's. For the add-ons of a page's own thread also wasi-libc's and libuv's |
| `package.template.json`, `package.README.md` | The package's manifest and its page |

Every library of `deps.json` and every add-on of `linked.json` gets a section by itself, so a new one is never left out; the JavaScript packages are
read from the program, by the paths its bundles hold. After a change of the toolchain's version, fetch the texts of `texts/` again.

The plugin (`../plugin/`) is plain ES modules that Node runs from `node_modules`; its tests are `node --test tests/plugin/*.test.mjs`, over `bare-pack`,
`bare-module-traverse` and `bare-semver` at the versions `package.template.json` names. `SHIM=<checkout of orivon-shim>` adds the runtime over the shim's own
`spawn`, in Node Workers.
