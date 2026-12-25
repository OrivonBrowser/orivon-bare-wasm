#!/bin/bash
# port.sh [name]...: builds libuv from src/libuv (node scripts/fetch.mjs libuv first) with CMake, then runs each program of port/ on the host. It needs the
# C library of libc/ (BW_SYSROOTS): the stock one has no file events and no sysinfo(). SHIM names a checkout of orivon-shim. PASS or FAIL is the last line.
set -eo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$root"
. scripts/env.sh
cmake -S src/libuv -B build/libuv -G Ninja -DCMAKE_TOOLCHAIN_FILE="$root/tests/libuv/toolchain.cmake" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DENABLE_CLANG_TIDY=OFF > /dev/null
ninja -C build/libuv uv_a > /dev/null
[ $# -gt 0 ] || set -- events memory priority detached names
bad=0
for name in "$@"; do
  d=build/port/$name; rm -rf "${d:?}"; mkdir -p "$d"
  # A program that starts itself asks for its own path, which the host answers with /program.wasm.
  if wasixcc -O2 -D_GNU_SOURCE -Isrc/libuv/include "tests/libuv/port/$name.c" build/libuv/libuv.a -lpthread -o "$d/program.wasm" &&
    timeout 60 scripts/run.sh --dir "$d" --argv0 /program.wasm "$d/program.wasm" < /dev/null > "$d.out" 2>&1; then echo "$name: PASS"
  else echo "$name: FAIL"; [ -f "$d.out" ] && grep -vE '^\s+at ' "$d.out" | head -12; bad=1; fi
done
[ $bad = 0 ] && echo PASS || { echo FAIL; exit 1; }
