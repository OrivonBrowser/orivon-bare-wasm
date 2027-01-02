# The program

`scripts/build.sh` makes `dist/bare.wasm`: [bare-sidecar](https://github.com/holepunchto/bare-sidecar)'s runtime, Bare, QuickJS through `libqjs`, `libuv` and
the add-ons of `addons.json`, linked into one executable.

| File | What it is |
|---|---|
| `addons.json` | The add-ons linked in, beside the ones Bare itself needs. **The only file to edit to add one** |
| `CMakeLists.txt` | Where the sources are, and the link. Every source and add-on is built by its own `CMakeLists.txt` |
| `intl/` | A script's `Intl`, and the locale methods that need one: `intl.js` makes the objects, `intl.c` asks the host's engine. Made at its first use, in every context and thread |
| `precompile/` | Compiles Bare's own JavaScript while building, so that no start and no thread does. It needs a C compiler for the computer that builds: `cc`, or `HOST_CC` |
| `tags.s` | What a loader would bring: the program is linked as one that loads nothing |
| `cmake/fetch.cmake` | Answers each `fetch_package()` from `deps.json` and `src/` |
| `cmake/wasix.cmake` | The toolchain file. The host is named `wasix-wasm32` |
| `cmake/Platform/WASIX.cmake` | What CMake must know of the system |
| `cmake/cmake-gn`, `cmake/cmake-napi` | Take the place of two packages that build things not made here: V8, and add-ons for Node.js |
| `package.json`, `package-lock.json` | The one `node_modules` of `src/`. Each add-on of `deps.json` is a workspace, so its source is used, never a published copy |
| `link-sources.sh` | Makes that true where npm does not |
| `bundler/` | What makes the JavaScript bundles while building. It runs in Node.js, so it is published packages |

## Build

```bash
bash scripts/toolchain.sh        # once
scripts/build.sh                 # fetches what is missing, configures once, compiles what changed
scripts/build.sh --asserts       # dist/bare-asserts.wasm: the same with every assert, to find out why something fails
SHIM=<checkout of orivon-shim> tests/m1-print.sh
```

It needs CMake 4, ninja, Node.js and npm. `BW_SYSROOTS` names the C library that `libc/build.sh` built, which it needs too: the stock one lacks `if_indextoname`. `BW_JOBS=4` compiles four files at a time (2 without it). After a change to a source in `src/`, run it again: only that file is
compiled. After fetching a source anew, or adding one, `scripts/build.sh --configure`.

## Add an add-on

1. A line in `addons.json`: `{ "addon": "bare-fs" }`. The name is one of `deps.json`'s add-ons.
2. If it does not compile, a patch in `patches/<add-on>/`, or `patches/<library>/`. Change it in `src/<name>`, then
   `git -C src/<name> diff > patches/<name>/0001-What-it-does.patch`, with a line above the diff that says what it stands for.
3. `scripts/build.sh --configure`.

Its libraries come by themselves: `fetch_package("github:owner/name#ref")` fetches and takes the entry of `deps.json` whose `ref` is that one, else the first
of that repository, and `fetch_package("https://...")` the one with that `url`. The program holds one copy of a library. Only a header-only library that `deps.json` has at several versions, as `libjstl` is, reaches each
add-on at its own.

Nothing is registered by hand: Bare's `BARE_MODULE()` does it from a constructor, and `bare.wasm --linked` then names it.

## More add-ons from a folder: a pack

A pack is a second program with everything of `bare.wasm` and some add-ons more, whose sources this repository does not list.

```bash
BW_MORE=<folder> scripts/build.sh      # dist/ as ever, and <folder>/dist/
```

| In the folder | What it is |
|---|---|
| `addons.json` | The add-ons added, in the shape of `bare/addons.json`. One that is linked in already is refused |
| `deps.json` | Their sources and libraries, in the shape of this repository's. A name it has already is refused. `{ "path": "<folder>" }` pins an add-on that the pack carries itself |
| `patches/<source>/NNNN-*.patch` | Changes to the pack's own sources |
| `addons.<name>.json` | Optional: some of the add-ons of `addons.json`, linked alone into one more program, `dist/<name>/` |
| `libraries.sh` | Optional: builds what CMake does not, such as the static library of a Rust add-on |
| `parts.json` | Optional: rules for the pack's notices, in the shape of `packaging/parts.json` |
| `dist/` | Made: `bare.wasm`, `linked.json`, `packages/`, `THIRD-PARTY-NOTICES` |

The pack is a second executable of the same build folder, made of the first one's objects and link, so nothing is compiled twice and `dist/bare.wasm` is the same
file with or without it (`tests/pack.sh`, with the pack in `tests/pack/`).

`libraries.sh` runs before CMake at every build, with `BW_ROOT`, `BW_SRC` (the sources, `src/<name>`) and `BW_BUILD` (the build folder, which CMake calls
`CMAKE_BINARY_DIR`), and the toolchain of `scripts/env.sh` on `PATH`. It builds incrementally, leaves each library where the add-on's `CMakeLists.txt` looks
(`RUST_STATIC_LIB`; with a `libraries.sh`, CMake is given `SKIP_CARGO_BUILD=ON`), and writes what it built and under which licences to
`<folder>/dist/libraries-notices.txt`, or the build fails. An add-on's patch then has to say what is so here: the target is `wasix-wasm32`; there is no
`_module` target, so what the add-on links it links to the target `add_bare_module` gives; and a cache variable such as `RUST_STATIC_LIB` is one for the
whole program, so two such add-ons need names of their own.

## How a script finds an add-on

There is no loader, so no `.bare` file is ever opened. Where another host finds `prebuilds/<host>/<name>@<version>.bare` in an add-on's package, the add-on that is
linked under the same name and version answers: `require('bare-fs')` works from a plain `node_modules` folder. No other version does, as an add-on only fits the
JavaScript it is published with: it is `ADDON_NOT_FOUND`, and the message names the linked version, at which the package has to be installed (`tests/linked-version.sh`).

In a bundle made for the host `wasix-wasm32` with `addons.json` as its built-ins, the same add-on is `builtin:<name>@<version>`, and the same rule holds; another version is then
`CANNOT_LOAD`, as on other hosts.

So `scripts/build.sh` writes `dist/packages/<scope__name>/` beside the program: what npm publishes of each linked add-on, from the source that was compiled, without its prebuilds, tests, C
and build files (`tests/packages.sh`). A test that installs packages does it through `tests/pin-linked.mjs`, which has npm put every linked add-on at its version.

`node tests/lay-modules.mjs <folder> <package>...` copies packages and all they need from `src/` into `<folder>/node_modules`, at the linked versions.

## Stacks and memory

A program in WebAssembly has two stacks. One is in its memory: 8 MB for the main thread and for every thread that names no size, as `libuv` gives on Linux.
The other belongs to the engine that runs it. It cannot be seen from the program, ends the program when it is used up, and is far smaller: 984 KB in V8 for a program
that may switch between stacks, which the host enters through `WebAssembly.promising`, and else what its thread has, 500 KB in a worker of a browser.

QuickJS throws a RangeError at 400 KB of the first stack, or at 192 KB where stack switching is not there. A function of QuickJS that
recurses must use about as much of one stack as of the other: `JS_STACK_PAD` in `patches/quickjs/` evens it out.

The program is built without asserts, as the published Bare is.
