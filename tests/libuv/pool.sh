#!/bin/bash
# pool.sh: builds libuv from src/libuv (node scripts/fetch.mjs libuv first) with CMake, then runs pool.c on the host, twenty times: it is about who comes
# first. SHIM names a checkout of orivon-shim. Prints PASS or FAIL as its last line.
set -eo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$root"
. scripts/env.sh
cmake -S src/libuv -B build/libuv -G Ninja -DCMAKE_TOOLCHAIN_FILE="$root/tests/libuv/toolchain.cmake" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DENABLE_CLANG_TIDY=OFF > /dev/null
ninja -C build/libuv uv_a > /dev/null
wasixcc -O2 -D_GNU_SOURCE -Isrc/libuv/include tests/libuv/pool.c build/libuv/libuv.a -lpthread -o build/pool.wasm
for i in $(seq 20); do timeout 60 scripts/run.sh build/pool.wasm > build/pool.out || { cat build/pool.out; echo FAIL; exit 1; }; done
cat build/pool.out
