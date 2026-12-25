#!/bin/bash
# driver.sh <folder>: what a configure script and a makefile ask of the compiler without linking. A preprocessor check says
# nothing on stderr, and -M and -MM write the dependencies.
set -eu
cd "$1"
printf '#include <limits.h>\nint x;\n' > pp.c
export WASIXCC_SYSROOT_PREFIX=${WASIXCC_SYSROOT_PREFIX:?source scripts/env.sh}
wasixcc -E pp.c > pp.i 2> pp.err || { echo "FAIL driver: -E fails"; cat pp.err; exit 1; }
[ ! -s pp.err ] || { echo "FAIL driver: -E writes to stderr:"; head -3 pp.err; exit 1; }
wasixcc -MM pp.c > pp.d 2> pp.err || { echo "FAIL driver: -MM fails"; head -3 pp.err; exit 1; }
grep -q '^pp.o: pp.c' pp.d || { echo "FAIL driver: -MM writes no rule"; exit 1; }
