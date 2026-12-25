#!/bin/bash
# link.sh: a configure's test for a function of a library declares it with another type and links it with -l. The program must
# still be one that loads, and the right call beside it must work. Needs scripts/env.sh sourced. Prints PASS or FAIL.
set -u
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT; cd "$d" || exit 1
export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes
echo 'int twice(int a, int b) { return (a + b) * 2; }' > lib.c
echo 'char twice(); int main(int argc, char **argv) { return argc > 9 ? twice() : 0; }' > probe.c
if wasixcc -O1 -c lib.c -o lib.o && llvm-ar rcs libtwice.a lib.o && wasixcc -O1 probe.c -o probe.wasm -L. -ltwice > log 2>&1; then echo PASS; else tail -3 log | cut -c1-200; echo FAIL; fi
