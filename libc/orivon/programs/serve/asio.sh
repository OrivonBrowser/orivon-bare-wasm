#!/bin/bash
# asio 1.36.0 (standalone) and the programs of its src/tests/unit, each built and run alone.
NAME=asio KIND=eh
URL=http://archive.ubuntu.com/ubuntu/pool/universe/a/asio/asio_1.36.0.orig.tar.bz2
SUM=7bf4dbe3c1ccd9cc4c94e6e6be026dcc2110f9201d286bb9500dc85d69825524
. "$(dirname "$0")/lib.sh"
FLAGS="-std=c++20 -O1 -w -DASIO_STANDALONE"
linux () { unpack linux; }
host () { unpack host; }
files () { (cd "$CACHE/$NAME/$1/src/tests/unit" && find . -name '*.cpp' ! -name '*windows*' ! -name 'unit_test.cpp' | sed 's,^\./,,' | sort); }
one () {
  local side=$1 f=$2 dir=$CACHE/$NAME/$1 name=${2%.cpp} work
  work=$dir/work/${name//\//_}; rm -rf "$work"; mkdir -p "$work/tmp"
  if [ "$side" = linux ]; then
    g++ $FLAGS -I"$dir/include" -I"$dir/src/tests" "$dir/src/tests/unit/$f" -o "$work/program" -lpthread > "$work/build.log" 2>&1 || { echo "BUILD $f"; return; }
    if (cd "$work" && timeout -k 5 90 ./program > run.log 2>&1); then echo "PASS $f"; else echo "FAIL $f $?"; fi
  else
    (wasm_env && timeout -k 5 600 $CXX $FLAGS -I"$dir/include" -I"$dir/src/tests" "$dir/src/tests/unit/$f" -o "$work/program.wasm" -lpthread) > "$work/build.log" 2>&1 || { echo "BUILD $f"; return; }
    if (cd "$work" && wasm 150 "$work" "$work/program.wasm" > run.log 2>&1 < /dev/null); then echo "PASS $f"; rm -f program.wasm "$work/program.wasm"; else echo "FAIL $f $?"; fi
  fi
}
export -f one wasm_env
tests () {
  local side=$1; export CACHE NAME FLAGS HERE WASM_DEPS SHIM BW_TOOLS
  files "$side" | grep -E "${TESTS:-.}" | { if [ "$side" = host ]; then while read -r f; do ! grep -qx "PASS $f" "$CACHE/$NAME/log/linux.results" || echo "$f"; done; else cat; fi; } |
    xargs -P "$JOBS" -I{} bash -c 'one "$0" "$1"' "$side" {} > "$CACHE/$NAME/log/$side.results"
  echo "RESULT $(grep -c ^PASS "$CACHE/$NAME/log/$side.results") of $(wc -l < "$CACHE/$NAME/log/$side.results")"
}
test_linux () { tests linux; }
test_host () { tests host; }
recipe "$@"
