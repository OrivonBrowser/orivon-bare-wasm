#!/bin/bash
# A source read from stdin builds as a file does, as configure scripts and makefiles try headers and flags: every line says ok.
command -v wasixcc > /dev/null || . "$(dirname "$0")/../../../scripts/env.sh"; export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no
d=$(mktemp -d); cd "$d" || exit 1; : > mine.h; bad=0
try () { if printf "$2" | eval "$3" > out 2>&1; then echo "ok $1"; else echo "NOT ok $1"; head -5 out; bad=1; fi; }
try header '#include <sys/mman.h>\n#include <stdio.h>\nint main(){}\n' 'wasixcc -std=c11 -x c - -c -o a.o'
try quoted '#include "mine.h"\n' 'wasixcc -x c - -fsyntax-only'
try link 'int main(){return 0;}\n' 'wasixcc -x c - -o a.wasm && test -s a.wasm'
try c++ '#include <vector>\nint main(){}\n' 'wasix++ -x c++ - -o b.wasm'
try macros '' 'wasixcc -E -dM -x c - | grep -q _REENTRANT'
rm -rf "$d"; exit $bad
