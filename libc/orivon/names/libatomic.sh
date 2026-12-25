#!/bin/bash
# libatomic.sh <sysroot>: the archive -latomic names. It is empty: what Linux keeps there is in libc.a.
set -eu
lib=$1/lib/wasm32-wasi
[ -f "$lib/libatomic.a" ] || "${BW_TOOLS:+$BW_TOOLS/llvm/bin/}llvm-ar" rc "$lib/libatomic.a"
