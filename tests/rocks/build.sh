#!/bin/bash
# build.sh [native]: RocksDB, librocksdb and the programs of this folder, without Bare: into build/rocks for WASIX, or into build/rocks-native
# for this computer. run.sh runs them. Needs CMake 4 and ninja, and BW_SYSROOTS as scripts/build.sh does. BW_JOBS: how many compilers at once (2).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
node "$ROOT/scripts/fetch.mjs" rocksdb librocksdb libuv
if [ "${1:-}" = native ]; then
  # libuv as it was before the patches for WASIX: this computer's own.
  out=$ROOT/build/rocks-native; uv=$ROOT/build/libuv-stock; rm -rf "$uv"; mkdir -p "$uv"
  git -C "$ROOT/src/libuv" archive "$(git -C "$ROOT/src/libuv" rev-list --max-parents=0 HEAD)" | tar x -C "$uv"
  set -- "-DROCKS_LIBUV=$uv" -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_FLAGS_RELEASE=-O2 -DCMAKE_CXX_FLAGS_RELEASE=-O2
else
  . "$ROOT/scripts/env.sh"; out=$ROOT/build/rocks
  set -- "-DCMAKE_TOOLCHAIN_FILE=$ROOT/bare/cmake/wasix.cmake"
fi
cmake -S "$ROOT/tests/rocks" -B "$out" -G Ninja -Wno-dev -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$out" --target drive own -j "${BW_JOBS:-2}"
