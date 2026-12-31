#!/bin/bash
# toolchain.sh: fetches the pinned WASIX toolchain into $BW_TOOLS (default: tools/ here). Linux x86_64. Running it again does nothing.
# Then `. scripts/env.sh` puts it on PATH.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd); T=${BW_TOOLS:-$ROOT/tools}; mkdir -p "$T"
WASIXCC=v0.4.7 LIBC=v2026-10-02.1 LLVM=21.1.206 BINARYEN=134.a
get() { curl -sSfL --retry 4 --retry-delay 2 -m 600 "$1"; }
G=https://github.com
[ -x "$T/bin/wasixcc" ] || { mkdir -p "$T/bin"; get $G/wasix-org/wasixcc/releases/download/$WASIXCC/wasixcc-x86_64-unknown-linux-gnu.tar.gz | tar xz -C "$T"; "$T/wasixccenv" install-executables "$T/bin" > /dev/null; } &
[ -x "$T/llvm/bin/clang" ] || { mkdir -p "$T/llvm"; get $G/wasix-org/llvm-project/releases/download/$LLVM/LLVM-Linux-x86_64.tar.gz | tar xz -C "$T/llvm"; } &
[ -x "$T/binaryen/bin/wasm-opt" ] || { mkdir -p "$T/binaryen"; get $G/WebAssembly/binaryen/releases/download/version_$BINARYEN/binaryen-version_$BINARYEN-x86_64-linux.tar.gz | tar xz -C "$T/binaryen" --strip-components=1; } &
for kind in "" -eh -ehpic -exnref-eh -exnref-ehpic; do
  [ -d "$T/sysroots/sysroot$kind/lib" ] || { mkdir -p "$T/sysroots"; d=$(mktemp -d "$T/sysroots/.new.XXXX")
    get $G/wasix-org/wasix-libc/releases/download/$LIBC/sysroot$kind.tar.gz | tar xz -C "$d"; mv "$d"/*/sysroot "$T/sysroots/sysroot$kind"; rm -rf "$d"; } &
done
wait
for f in bin/wasixcc llvm/bin/clang binaryen/bin/wasm-opt sysroots/sysroot-ehpic/lib; do [ -e "$T/$f" ] || { echo "toolchain: $f is missing" >&2; exit 1; }; done
# The compiler takes -fPIC in a build with fork (scripts/wasixcc), and the linker our order of the libraries (scripts/wasm-ld).
for n in wasixcc wasix++ wasixcc++; do rm -f "$T/bin/$n"; install -m 755 "$ROOT/scripts/wasixcc" "$T/bin/$n"; done
rm -f "$T/llvm/bin/wasm-ld"; install -m 755 "$ROOT/scripts/wasm-ld" "$T/llvm/bin/wasm-ld"
# The compiler itself, with what it gets wrong for WebAssembly mended (scripts/clang).
for n in clang clang++; do rm -f "$T/llvm/bin/$n"; install -m 755 "$ROOT/scripts/clang" "$T/llvm/bin/$n"; done
# In front of it, what an object says of the functions a C file calls without knowing them, for the linker's scripts/fit-calls.
mkdir -p "$T/llvm/mended"; ln -sfn ../bin/clang-21 "$T/llvm/mended/clang-21"
for n in clang clang++; do mv -f "$T/llvm/bin/$n" "$T/llvm/mended/$n"; install -m 755 "$ROOT/scripts/clang-declared" "$T/llvm/bin/$n"; done
install -m 755 "$ROOT/scripts/fit-calls" "$T/llvm/bin/fit-calls"
# And which calls hand on what is gone when it is read, for fit-calls.
install -m 644 "$ROOT/scripts/gone-frames" "$T/llvm/bin/gone-frames"
# The tools of the build with both shared libraries and fork (scripts/wasixcc).
mkdir -p "$T/llvm-forkpic/bin"; for n in clang clang++ wasm-ld; do install -m 755 "$ROOT/scripts/forkpic-llvm" "$T/llvm-forkpic/bin/$n"; done
# libc++'s headers agree with its archive under the names scripts/wasixcc defines.
bash "$ROOT/libc/orivon/predefines/cxx.sh" "$T"/sysroots/sysroot*
echo "toolchain: ready in $T"
