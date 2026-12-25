#!/bin/bash
# levels.sh <work folder>: every level a compiler takes links in the build with fork, where the level is also passed to
# wasm-opt, which knows fewer of them. The kit's fork build always takes this way (WASIXCC_WASM_OPT_FLAGS).
set -u
work=$1; here=$(cd "$(dirname "$0")" && pwd); failed=0
printf '#include <stdio.h>\n#include <sys/wait.h>\n#include <unistd.h>\nint main(void){int s=1;pid_t p=fork();if(p==0)_exit(0);waitpid(p,&s,0);return s!=0;}\n' > "$work/levels.c"
for level in -O -Og -O2 -O4 -O5 -O9 -Os -Ofast; do
  if ! WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes WASIXCC_WASM_OPT_FLAGS=-O1 wasixcc $level "$work/levels.c" -o "$work/levels.wasm" > "$work/build.log" 2>&1; then
    echo "FAIL $level does not link: $(grep -m1 -iE 'unknown|error' "$work/build.log")"; failed=1
  fi
done
exit $failed
