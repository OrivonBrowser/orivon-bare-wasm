#!/bin/bash
# info.sh: builds libuv from src/libuv (node scripts/fetch.mjs libuv first) with CMake, then runs info.c on the host.
# SHIM names a checkout of orivon-shim. Prints PASS or FAIL as its last line.
set -eo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$root"
. scripts/env.sh
cmake -S src/libuv -B build/libuv -G Ninja -DCMAKE_TOOLCHAIN_FILE="$root/tests/libuv/toolchain.cmake" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DENABLE_CLANG_TIDY=OFF > /dev/null
ninja -C build/libuv uv_a > /dev/null
mkdir -p build/info
wasixcc -O2 -D_GNU_SOURCE -Isrc/libuv/include tests/libuv/info.c build/libuv/libuv.a -lpthread -o build/info/info.wasm
timeout 60 scripts/run.sh build/info/info.wasm || { echo FAIL; exit 1; }
# Every member of the library is linked in, so the one built from wasix.c is taken out of a copy of it.
cp build/libuv/libuv.a build/info/libuv-rest.a
llvm-ar d build/info/libuv-rest.a wasix.c.obj
# Under names of their own: a C library that has getifaddrs() would meet the one of ifaddrs.c.
wasixcc -O2 -U__linux__ -U__linux -Ulinux -D_GNU_SOURCE -DUV_HAVE_GETIFADDRS -Dgetifaddrs=test_getifaddrs -Dfreeifaddrs=test_freeifaddrs -Isrc/libuv/include -Isrc/libuv/src tests/libuv/ifaddrs.c src/libuv/src/unix/wasix.c build/info/libuv-rest.a -lpthread -o build/info/ifaddrs.wasm
timeout 60 scripts/run.sh build/info/ifaddrs.wasm || { echo FAIL; exit 1; }
