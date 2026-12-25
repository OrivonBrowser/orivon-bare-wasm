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
