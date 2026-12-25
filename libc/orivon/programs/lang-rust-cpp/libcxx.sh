#!/bin/bash
# LLVM 21 libc++'s own tests of threads, filesystem and <chrono>, each a program of its own.
#   libcxx.sh test-linux|test-host [folder...]   folder: thread, input.output/filesystems, time (all by default)
# Result lines in $OUT/libcxx-<side>/result; a run goes on where an earlier one stopped. test-linux uses this computer's
# compiler and its standard library, so a test that looks at libc++'s own names may fail there and still pass here.
# Needs scripts/env.sh sourced, libc/dev.sh eh run and SHIM naming the host. PROG_OUT and JOBS (2) may be set.
. "$(dirname "$0")/../lang2/common.sh"
OUT=${PROG_OUT:-$ROOT/build/programs-lang-rust-cpp}; mkdir -p "$OUT/src"
TAG=llvmorg-21.1.2
S=$OUT/src/llvm/libcxx/test

fetch_tests () {
  [ -d "$S/std/time" ] || { git clone -q --depth 1 --filter=blob:none --sparse -b $TAG https://github.com/llvm/llvm-project "$OUT/src/llvm" &&
    git -C "$OUT/src/llvm" sparse-checkout set libcxx/test/std/thread libcxx/test/std/input.output/filesystems libcxx/test/std/time libcxx/test/support; }
  chmod -R a+rX "$OUT/src"
}

one () { # one <linux|host> <test path under std/>
  local side=$1 t=$2 name work flags status=0 cxx
  name=${t//\//_}; name=${name%.pass.cpp}
  work=$OUT/libcxx-$side/work/$name; rm -rf "$work"; mkdir -p "$work/tmp"
  flags=$(sed -n 's,^// ADDITIONAL_COMPILE_FLAGS\(([^)]*)\)\?: *,,p' "$S/std/$t" | grep -v '%' | tr '\n' ' ')
  case $side in linux) cxx=c++ ;; host) . "$OUT/wasm-env.sh"; export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_RUN_WASM_OPT=no; cxx=wasix++ ;; esac
  case $t in *.compile.pass.cpp)
    timeout -k 5 400 $cxx -std=c++2b -w -c -o "$work/o.o" -pthread $flags -I"$S/support" "$S/std/$t" > "$work/build.log" 2>&1 && { echo "PASS $t"; rm -rf "$work"; } || echo "BUILD $t"
    return ;;
  esac
  timeout -k 5 400 $cxx -std=c++2b -O1 -w -pthread $flags -I"$S/support" "$S/std/$t" -o "$work/program" > "$work/build.log" 2>&1 || { echo "BUILD $t"; return; }
  chmod -R a+rwX "$work"
  if [ $side = linux ]; then sandbox "$work" sh -c "exec timeout -k 5 60 ./program" > "$work/run.log" 2>&1 || status=$?
  else sandbox "$work" sh -c "HOSTRUN_ROOT='$work' HOSTRUN_SECONDS=90 SHIM='$SHIM' exec timeout -k 5 110 '$HERE/hostrun' ./program" > "$work/run.log" 2>&1 || status=$?; fi
  if [ $status = 0 ]; then echo "PASS $t"; rm -rf "$work"; else echo "FAIL $t $status"; rm -f "$work/program"; fi
}

tests () { # tests <linux|host> <folder...>
  local side=$1 d; shift
  fetch_tests; mkdir -p "$OUT/libcxx-$side/work"; touch "$OUT/libcxx-$side/result"
  [ $side = linux ] || wasm_env_file; chmod -R a+rX "$OUT"
  for d in ${@:-thread input.output/filesystems time}; do
    (cd "$S/std" && find "$d" -name '*.pass.cpp' | sort) | grep -v -x -F -f <(awk '{print $2}' "$OUT/libcxx-$side/result") |
      xargs -r -I{} -P "$JOBS" bash "$SELF" one $side {} >> "$OUT/libcxx-$side/result"
  done
  echo "$side: $(grep -c '^PASS' "$OUT/libcxx-$side/result") of $(wc -l < "$OUT/libcxx-$side/result"), $(grep -c '^BUILD' "$OUT/libcxx-$side/result") did not build"
}
SELF=$(cd "$(dirname "$0")" && pwd)/${0##*/}
if [ "${1:-}" = one ]; then shift; one "$@"; exit 0; fi
linux () { fetch_tests; }
wasm () { fetch_tests; wasm_env_file; }
test_linux () { tests linux "$@"; }
test_host () { tests host "$@"; }
steps "$@"
