#!/bin/bash
# libudx.sh: libudx's own test/, every program that needs no outside network, on the host and on this machine's Linux over the same libuv.
# SHIM names a checkout of orivon-shim. UV_SOURCE names the libuv tree for WASIX (default: src/libuv-wasix) and UV_TOOLCHAIN its CMake
# toolchain file. STANDINS=0 links none of standins.c: for a C library (BW_SYSROOTS) and a libuv that answer by themselves.
# Prints one line per failing program and the two counts; PASS when the host passes what Linux does.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); . "$ROOT/tests/addons/flags.sh"; . "$ROOT/scripts/env.sh"
: "${SHIM:?SHIM names a checkout of orivon-shim}"; B=${OUT:-$ROOT/build/libudx-test}; J=${JOBS:-4}; UV_SOURCE=${UV_SOURCE:-$S/libuv-wasix}
mkdir -p "$B/wasix" "$B/linux"
UV_TOOLCHAIN=${UV_TOOLCHAIN:-$UV_SOURCE/wasix-toolchain.cmake}
[ "${STANDINS:-1}" = 1 ] && { export STANDIN_ARGS="$ROOT/tests/addons/standins.c -Wl,--wrap=setsockopt -Wl,--wrap=getsockopt"; [ -d "$WASIXCC_SYSROOT_PREFIX/sysroot-ehpic" ] && export WASIXCC_SYSROOT=$WASIXCC_SYSROOT_PREFIX/sysroot-ehpic; }
cmake -S "$UV_SOURCE" -B "$B/uv-wasix" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$UV_TOOLCHAIN" -DCMAKE_BUILD_TYPE=Release -DLIBUV_BUILD_TESTS=OFF > "$B/uv-wasix.log" 2>&1 && ninja -C "$B/uv-wasix" uv_a >> "$B/uv-wasix.log" 2>&1 || { tail -20 "$B/uv-wasix.log"; exit 1; }
unset WASIXCC_SYSROOT; UV_WASIX=$B/uv-wasix/libuv.a
cmake -S "$S/libuv" -B "$B/uv-linux" -G Ninja -DCMAKE_BUILD_TYPE=Release -DLIBUV_BUILD_TESTS=OFF > "$B/uv-linux.log" 2>&1 && ninja -C "$B/uv-linux" uv_a >> "$B/uv-linux.log" 2>&1 || { tail -20 "$B/uv-linux.log"; exit 1; }
srcs=; for f in $UDX_SOURCES; do srcs="$srcs $S/libudx/src/$f.c"; done
INC="-I$S/libudx/include -I$S/libudx/src"
build () {
  local kind=$1 n=$2 src
  src=$S/libudx/test/$n.c; [ -f "$src" ] || src=$ROOT/tests/addons/$n.c
  if [ "$kind" = linux ]; then gcc -O2 -std=gnu11 -D_GNU_SOURCE $INC -I"$S/libuv/include" "$B"/linux/obj/*.o "$src" "$B/uv-linux/libuv.a" -lpthread -ldl -lm -o "$B/linux/$n"
  else wasixcc -O2 -std=gnu11 -D_GNU_SOURCE $INC -I"$UV_SOURCE/include" "$B"/wasix/obj/*.o ${STANDIN_ARGS:-} "$src" "$UV_WASIX" -lm -o "$B/wasix/$n.wasm"; fi > "$B/$kind/$n.log" 2>&1
}
for kind in linux wasix; do
  mkdir -p "$B/$kind/obj"; for f in $srcs; do o=$B/$kind/obj/$(basename "$f" .c).o
    if [ $kind = linux ]; then gcc -O2 -std=gnu11 -D_GNU_SOURCE $INC -I"$S/libuv/include" -c "$f" -o "$o"; else wasixcc -O2 -std=gnu11 -D_GNU_SOURCE $INC -I"$UV_SOURCE/include" -c "$f" -o "$o"; fi || exit 1
  done
done
# The list is upstream's own (test/CMakeLists.txt), and so is what it skips.
tests=$(sed -n '/^list(APPEND tests$/,/^)/p' "$S/libudx/test/CMakeLists.txt" | sed '1d;$d' | tr -d ' ' | grep -vx stream-write-read-perf)
for kind in linux wasix; do
  : > "$B/$kind.txt"
  for n in $tests; do build $kind $n & while [ "$(jobs -r | wc -l)" -ge "$J" ]; do wait -n; done; done; wait
  # One at a time: the programs share ports.
  for n in $tests; do
    if [ $kind = linux ]; then [ -x "$B/linux/$n" ] || { echo "$n BUILD"; continue; }; timeout 60 "$B/linux/$n" >> "$B/linux/$n.log" 2>&1
    else [ -f "$B/wasix/$n.wasm" ] || { echo "$n BUILD"; continue; }; timeout 90 "$ROOT/scripts/run.sh" "$B/wasix/$n.wasm" >> "$B/wasix/$n.log" 2>&1; fi
    rc=$?; [ $rc = 0 ] && echo "$n ok" || echo "$n rc$rc"
  done > "$B/$kind.txt"
  echo "$kind: $(grep -c ' ok$' "$B/$kind.txt") of $(wc -l < "$B/$kind.txt")"; grep -v ' ok$' "$B/$kind.txt" | sed "s/^/  $kind /"
done
# Under load: 10 MB and 100 MB over one stream, then 200 sockets at once. Numbers only; a byte lost or wrong fails.
load=0
for kind in linux wasix; do
  build $kind udx-load || { echo "udx-load BUILD $kind"; load=1; continue; }
  for args in "1 10000000" "1 100000000" "100 1000000"; do
    if [ $kind = linux ]; then line=$(timeout 300 "$B/linux/udx-load" $args 2> "$B/linux/udx-load.err") || load=1; else line=$(timeout 300 "$ROOT/scripts/run.sh" "$B/wasix/udx-load.wasm" $args 2> "$B/wasix/udx-load.err") || load=1; fi
    echo "$kind load $args: ${line:-none}"
  done
done
[ $load = 0 ] || echo "load: FAIL"
if [ -z "$(comm -23 <(grep ' ok$' "$B/linux.txt" | sort) <(grep ' ok$' "$B/wasix.txt" | sort))" ]; then echo PASS; else echo FAIL; exit 1; fi
