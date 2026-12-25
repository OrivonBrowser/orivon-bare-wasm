#!/bin/bash
# build-suite.sh <libuv | libuv-wasix>: builds libuv's own tests from src/<name> into build/t-<name>/uv_run_tests_a, for suite.mjs.
# For the 1.51 port (libuv-wasix) the stubs are linked in; its test sources need the same test-only changes as the last patch.
set -eo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$root"; name=$1
. scripts/env.sh
extra=()
if [ "$name" = libuv-wasix ]; then
  mkdir -p build; wasixcc -O2 -c -Isrc/libuv-wasix/include tests/libuv/stubs-1.51.c -o build/stubs151.o
  extra=(-DCMAKE_C_STANDARD_LIBRARIES="$root/build/stubs151.o")
fi
cmake -S "src/$name" -B "build/t-$name" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$root/tests/libuv/toolchain.cmake" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DENABLE_CLANG_TIDY=OFF "${extra[@]}" > /dev/null
ninja -C "build/t-$name" uv_run_tests_a > /dev/null
