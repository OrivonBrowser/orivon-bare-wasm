#!/bin/bash
# build.sh [bare]: builds dist/bare.wasm, and dist/packages/ with the JavaScript of what is linked in. Needs CMake 4, ninja and Node.js on PATH, and the toolchain of scripts/toolchain.sh.
# It fetches what is missing, configures once, and compiles only what changed. BW_JOBS: how many compilers at once (2).
# --configure runs CMake again; needed only after a change it cannot see, such as a new source fetched into src/.
# --asserts builds dist/bare-asserts.wasm, in a folder of its own: the same program with every assert compiled in. The first that fails names its
# file and line and ends the program with 134.
# BW_MORE=<folder> builds a pack too: a second program with more add-ons, in <folder>/dist/ (bare/README.md).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd); . "$ROOT/scripts/env.sh"
again=no kind=Release name=bare
for arg in "$@"; do
  case $arg in
    --configure) again=yes ;;
    --asserts) kind=Asserts name=bare-asserts ;;
    bare) ;;
    *) echo "build.sh: no target named $arg" >&2; exit 64 ;;
  esac
done
SRC=$ROOT/src; OUT=$ROOT/build/$name; mkdir -p "$SRC" "$OUT" "$ROOT/dist"
MORE=
if [ -n "${BW_MORE:-}" ]; then MORE=$(cd "$BW_MORE" && pwd); export BW_MORE=$MORE; node "$ROOT/scripts/more.mjs" check; mkdir -p "$MORE/dist"; fi

# Bare, its engine, and every add-on: all add-ons are workspaces of the one node_modules. CMake fetches the libraries they ask for.
node "$ROOT/scripts/fetch.mjs" bare bare-sidecar libqjs quickjs $(node -p "Object.keys(require('$ROOT/deps.json').addons).join(' ')") ${MORE:+$(node "$ROOT/scripts/more.mjs" names)} |
  grep -v ': there already$' || true

# A source is fetched once: a patch that came or changed later is not in it. fetch.mjs commits each patch under its file name.
for patch in "$ROOT"/patches/*/*.patch ${MORE:+"$MORE"/patches/*/*.patch}; do
  [ -e "$patch" ] || continue
  source=$(basename "$(dirname "$patch")") folder=$SRC/$(basename "$(dirname "$patch")")
  [ -e "$folder/.git" ] || continue
  commit=$(git -C "$folder" log --format='%H %s' | awk -v name="$(basename "$patch")" '$2 == name && !seen++ { print $1 }')
  if [ -n "$commit" ]; then
    [ "$(git -C "$folder" show "$commit" | git patch-id --stable | cut -d' ' -f1)" = "$(git patch-id --stable < "$patch" | cut -d' ' -f1)" ] && continue
  fi
  git -C "$folder" apply --reverse --check "$patch" 2> /dev/null ||
    echo "build.sh: src/$source is without $(basename "$patch") as it is now: node scripts/fetch.mjs --fresh $source" >&2
done

# libqjs keeps patches of its own for QuickJS.
if [ ! -e "$SRC/quickjs/.git/libqjs-patches" ]; then
  for patch in "$SRC"/libqjs/patches/*.patch; do git -C "$SRC/quickjs" apply --index "$patch"; done
  touch "$SRC/quickjs/.git/libqjs-patches"
fi

if ! cmp -s "$ROOT/bare/package-lock.json" "$SRC/node_modules/.from-lock"; then
  cp "$ROOT/bare/package.json" "$ROOT/bare/package-lock.json" "$SRC/"
  # From nothing: npm does not put back all that went with an add-on's folder.
  rm -rf "${SRC:?}/node_modules"
  for workspace in $(node -p "require('$ROOT/bare/package.json').workspaces.join(' ')"); do rm -rf "${SRC:?}/${workspace:?}/node_modules"; done
  # Not `npm ci`: npm leaves two of the workspaces out of its own lock file, and then refuses the file. link-sources.sh links them.
  # Its real path: npm finds no workspace below a link.
  npm --prefix "$(realpath "$SRC")" install --ignore-scripts --omit=dev --no-audit --no-fund
  bash "$ROOT/bare/link-sources.sh" "$SRC"
  for patch in "$ROOT"/patches/cmake-bare/*.patch; do patch -s -p1 -d "$SRC/node_modules/cmake-bare" < "$patch"; done
  cp "$ROOT/bare/package-lock.json" "$SRC/node_modules/.from-lock"
fi

if ! cmp -s "$ROOT/bare/bundler/package-lock.json" "$SRC/.bundler/node_modules/.from-lock"; then
  mkdir -p "$SRC/.bundler"
  cp "$ROOT/bare/bundler/package.json" "$ROOT/bare/bundler/package-lock.json" "$SRC/.bundler/"
  npm --prefix "$SRC/.bundler" ci --ignore-scripts --no-audit --no-fund
  cp "$ROOT/bare/bundler/package-lock.json" "$SRC/.bundler/node_modules/.from-lock"
fi

targets=(bare_wasm_executable) libraries=()
if [ -n "$MORE" ]; then
  node "$ROOT/scripts/more.mjs" link
  # Static libraries that CMake does not build: left where the add-on looks for them, below the build folder.
  if [ -e "$MORE/libraries.sh" ]; then
    BW_ROOT=$ROOT BW_SRC=$SRC BW_BUILD=$OUT bash "$MORE/libraries.sh"
    libraries=(-DSKIP_CARGO_BUILD=ON)
  fi
  targets+=(bare_wasm_more)
  for subset in $(node "$ROOT/scripts/more.mjs" subsets); do targets+=("bare_wasm_more_$subset"); done
fi
# Another pack, or none, than the folder was configured for.
[ ! -e "$OUT/CMakeCache.txt" ] || [ "$(sed -n 's/^BW_MORE:[A-Z]*=//p' "$OUT/CMakeCache.txt")" = "$MORE" ] || again=yes

if [ $again = yes ] || [ ! -e "$OUT/build.ninja" ]; then
  cmake -S "$ROOT/bare" -B "$OUT" -G Ninja -Wno-dev -DCMAKE_BUILD_TYPE=$kind \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/bare/cmake/wasix.cmake" -DBW_MORE="$MORE" ${libraries[@]+"${libraries[@]}"}
fi
cmake --build "$OUT" --target "${targets[@]}" -j "${BW_JOBS:-2}"
cp "$OUT/bare.wasm" "$ROOT/dist/$name.wasm"
made=("$ROOT/dist/$name.wasm")
if [ -n "$MORE" ]; then
  cp "$OUT/more/bare.wasm" "$MORE/dist/$name.wasm"; made+=("$MORE/dist/$name.wasm")
  for subset in $(node "$ROOT/scripts/more.mjs" subsets); do
    mkdir -p "$MORE/dist/$subset"; cp "$OUT/more-$subset/bare.wasm" "$MORE/dist/$subset/$name.wasm"; made+=("$MORE/dist/$subset/$name.wasm")
  done
fi
# What Orivon's host rewrites in a program before it runs is done here once, or every start does it: 0.15 to 0.45 s. SHIM names a checkout of orivon-shim that has the script.
if [ -e "${SHIM:-}/scripts/wasix-runnable.mjs" ]; then for program in "${made[@]}"; do node "$SHIM/scripts/wasix-runnable.mjs" "$program"; done
else echo "build.sh: SHIM names no orivon-shim with scripts/wasix-runnable.mjs: each start rewrites the program itself" >&2; fi
for program in "${made[@]}"; do echo "${program#"$ROOT/"}: $(stat -c %s "$program") bytes"; done
[ $name != bare ] || node "$ROOT/scripts/packages.mjs"
