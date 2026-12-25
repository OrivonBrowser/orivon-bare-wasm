#!/bin/sh
# Inline assembly written for x86 does not compile for this target. Run after libc/dev.sh, with wasixcc on PATH.
work=$(mktemp -d)
printf 'int main(void){int x;__asm__("movl $1,%%0":"=r"(x));return x;}\n' > "$work/asm.c"
if WASIXCC_SYSROOT_PREFIX="$(cd "$(dirname "$0")/../../../.." && pwd)/build/sysroots" \
    wasixcc "$work/asm.c" -o "$work/asm.wasm" 2> "$work/log"; then
  echo "x86 assembly: compiled"
  status=1
else
  echo "x86 assembly: refused by the compiler"
  status=0
fi
rm -rf "$work"
exit $status
