#!/bin/bash
# mainlib.sh [folder]: links programs whose main is not where the linker looks first, and runs them. A main in a library of
# its own (gtest_main) must win over the C library's stand-in, a main of three parameters must be called with its envp, and
# -fno-exceptions must build in the build with exceptions, and a program's function must win over the C library's of the
# same name, of the same type or another, while a name its own objects define twice stays an error. Needs scripts/env.sh sourced and SHIM.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd); out=${1:-$root/build/tests/mainlib}; mkdir -p "$out"; cd "$out"
AR=${BW_TOOLS:+$BW_TOOLS/llvm/bin/}llvm-ar
printf 'int main(int argc, char **argv) { return argc + 6; }\n' > lib.c
printf 'int unrelated;\n' > user.c
printf 'int main(int c, char **v, char **e) { return e && *v && c == 1 ? 8 : 1; }\n' > three.c
printf '#include <string>\nint main() { std::string nine = "123456789"; return nine.size(); }\n' > quiet.cpp
printf 'int res_init(int x) { return x + 8; }\nint main(void) { return res_init(2); }\n' > typed.c
printf 'int res_init(void) { return 11; }\nint main(void) { return res_init(); }\n' > same.c
printf 'int twice(void) { return 1; }\n' > twice.c
printf 'int twice(void) { return 2; }\nint main(void) { return twice(); }\n' > again.c
wasixcc -O1 typed.c -o typed.wasm 2> typed.log
wasixcc -O1 same.c -o same.wasm
! wasixcc -O1 twice.c again.c -o twice.wasm 2> twice.log
grep -q 'duplicate symbol: twice' twice.log
wasixcc -O1 -c lib.c -o lib.o; wasixcc -O1 -c user.c -o user.o
rm -f libstarted.a; "$AR" rcs libstarted.a lib.o
wasixcc user.o libstarted.a -o lib.wasm -Wl,--as-needed,--hash-style=gnu,-rpath-link,/nowhere,--exclude-libs,ALL,--no-undefined
wasixcc -O1 three.c -o three.wasm 2> three.log
! grep -q 'signature mismatch' three.log
wasix++ -O1 -fno-exceptions quiet.cpp -o quiet.wasm
for pair in lib:7 three:8 quiet:9 typed:10 same:11; do
  status=0; timeout -k 5 30 bash "$root/scripts/run.sh" "${pair%:*}.wasm" > run.log 2>&1 || status=$?
  [ "$status" = "${pair#*:}" ] || { echo "FAIL ${pair%:*}: status $status"; head -5 run.log; exit 1; }
done
# A main in a static library links and runs in every build, the two that load libraries among them.
printf '#include <stdio.h>\nint main(int argc, char **argv) { puts("main from a library"); return 0; }\n' > own.c
printf 'int helper;\n' > other.c
for kind in eh fork pic forkpic; do
  case $kind in fork) set -- no no ;; eh) set -- yes no ;; pic) set -- yes yes ;; forkpic) set -- no yes ;; esac
  rm -f own.a
  WASIXCC_WASM_EXCEPTIONS=$1 WASIXCC_PIC=$2 wasixcc -c own.c -o own.o; "$AR" rcs own.a own.o
  WASIXCC_WASM_EXCEPTIONS=$1 WASIXCC_PIC=$2 wasixcc -c other.c -o other.o
  WASIXCC_WASM_EXCEPTIONS=$1 WASIXCC_PIC=$2 wasixcc other.o own.a -o "$kind.wasm"
  [ "$(timeout 60 bash "$root/scripts/run.sh" "$kind.wasm")" = "main from a library" ] || { echo "FAIL mainlib: the $kind program does not say it"; exit 1; }
done
