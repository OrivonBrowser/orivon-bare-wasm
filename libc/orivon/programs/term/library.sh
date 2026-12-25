#!/bin/bash
# library.sh <sysroot> <kind>: builds liborivon-main3.a, which scripts/wasm-ld names after the program's objects and
# libraries. dev.sh and build.sh run it for each kind.
set -eu
here=$(cd "$(dirname "$0")" && pwd); sysroot=$1; lib=$sysroot/lib/wasm32-wasi
case $2 in
  fork) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no ;;
  eh) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no ;;
  pic) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes ;;
  forkpic) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=yes ;;
esac
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
env "$@" WASIXCC_SYSROOT="$sysroot" WASIXCC_RUN_WASM_OPT=no wasixcc -c -O2 "$here/main/main_env.c" -o "$work/main_env.o"
rm -f "$lib/liborivon-main3.a"; "${BW_TOOLS:+$BW_TOOLS/llvm/bin/}llvm-ar" rcs "$lib/liborivon-main3.a" "$work/main_env.o"
