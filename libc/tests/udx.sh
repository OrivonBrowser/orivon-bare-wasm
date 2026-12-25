#!/bin/bash
# udx.sh [folder]: builds libudx, unchanged, with libuv for WASIX and udx.c into <folder>/udx.wasm (build/tests). Needs scripts/env.sh sourced
# and `node scripts/fetch.mjs libudx libuv`.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); OUT=${1:-$ROOT/build/tests}; O=$OUT/udx-objects
UV=$ROOT/src/libuv UDX=$ROOT/src/libudx
rm -rf "$O"
mkdir -p "$O"
cmake -S "$UV" -B "$O/uv" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ROOT/tests/libuv/toolchain.cmake" -DCMAKE_BUILD_TYPE=Release -DLIBUV_BUILD_TESTS=OFF > "$O/uv.log" 2>&1
ninja -C "$O/uv" -j 2 uv_a >> "$O/uv.log" 2>&1 || { tail -20 "$O/uv.log"; exit 1; }
flags="-std=gnu11 -O2 -pthread -D_GNU_SOURCE -I$UV/include -I$UDX/include"
for source in cirbuf endian queue udx udx_rate udx_sack_tree udx_stream_table win_filter win_filter_f64 udx_bbr io_posix; do
  wasixcc $flags -w -c "$UDX/src/$source.c" -o "$O/$source.o"
done
wasixcc $flags "$ROOT/libc/tests/udx.c" "$O"/*.o "$O/uv/libuv.a" -lm -o "$OUT/udx.wasm"
