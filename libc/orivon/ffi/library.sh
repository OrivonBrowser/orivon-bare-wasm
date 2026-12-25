#!/bin/bash
# library.sh <sysroot> <kind>: builds libffi.a and its pkg-config file into a sysroot. dev.sh and build.sh run it for each kind.
set -eu
here=$(cd "$(dirname "$0")" && pwd); sysroot=$1; lib=$sysroot/lib/wasm32-wasi
case $2 in
  fork) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no ;;
  eh) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no ;;
  pic) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes ;;
  forkpic) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=yes ;;
esac
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
for source in "$here"/src/*.c; do
  env "$@" WASIXCC_SYSROOT="$sysroot" WASIXCC_RUN_WASM_OPT=no wasixcc -c -O2 -D_GNU_SOURCE "$source" -o "$work/$(basename "$source" .c).o"
done
rm -f "$lib/libffi.a"; "${BW_TOOLS:+$BW_TOOLS/llvm/bin/}llvm-ar" rcs "$lib/libffi.a" "$work"/*.o
mkdir -p "$lib/pkgconfig"
printf 'Name: libffi\nDescription: calls by a type known when the program runs\nVersion: 3.4.8\nLibs: -lffi\nCflags:\n' > "$lib/pkgconfig/libffi.pc"
