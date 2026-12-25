#!/bin/bash
# zlib's own test programs on the host. Needs SHIM, wasixcc on PATH (scripts/env.sh) and build/zlib:
#   cmake -S src/zlib -B build/zlib -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/bare/cmake/wasix.cmake && cmake --build build/zlib
# infcover is linked here, without the coverage counters its CMake target asks for.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); . "$ROOT/scripts/env.sh"
: "${SHIM:?SHIM names a checkout of orivon-shim}"
Z=$ROOT/build/zlib; work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; bad=0
wasixcc -O2 -I "$ROOT/src/zlib" -I "$Z" "$ROOT/src/zlib/test/infcover.c" "$Z/libz.a" -o "$Z/test/infcover.wasm" || { echo "zlib: FAIL (infcover link)"; exit 1; }
say () { [ $2 = 0 ] && echo "$1: ok" || { echo "$1: exit $2"; bad=1; }; }
for p in zlib_static_example zlib_static_example64 infcover; do
  timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$Z/test/$p.wasm" > "$work/$p.log" 2>&1; say $p $?
done
for i in $(seq 1 2000); do echo "line $i of a file that goes through minigzip and back"; done > "$work/plain"
timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$Z/test/static_minigzip.wasm" < "$work/plain" > "$work/packed" 2>"$work/minigzip.log"; say "minigzip" $?
gunzip -c < "$work/packed" | cmp -s - "$work/plain"; say "minigzip read by gunzip" $?
timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$Z/test/static_minigzip.wasm" -d < "$work/packed" > "$work/back" 2>>"$work/minigzip.log"; say "minigzip -d" $?
cmp -s "$work/back" "$work/plain"; say "minigzip round trip" $?
[ $bad = 0 ] && echo "zlib: PASS" || { echo "zlib: FAIL"; exit 1; }
