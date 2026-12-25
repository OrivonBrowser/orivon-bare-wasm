#!/bin/bash
# Boost 1.88: context, filesystem, interprocess, process (v2) and asio, each with its own tests.
#   boost.sh test-linux|test-host [lib...]     result lines in $OUT/boost-<side>/result-<lib>
# A test counts when it passes with this computer's compiler. Needs scripts/env.sh sourced, libc/dev.sh eh fork run and
# SHIM naming the host. PROG_OUT (build/programs-lang-rust-cpp) and JOBS (2) may be set.
#
# Boost.Context is built as its own "context-impl=ucontext" (no assembly runs in WebAssembly). Boost.Process needs
# fork(), so it takes the build with fork, which keeps C++ exceptions (libc/orivon/eh).
. "$(dirname "$0")/../lang2/common.sh"
OUT=${PROG_OUT:-$ROOT/build/programs-lang-rust-cpp}; mkdir -p "$OUT/src" "$OUT/dl"
URL=https://github.com/boostorg/boost/releases/download/boost-1.88.0/boost-1.88.0-cmake.tar.gz
SUM=dcea50f40ba1ecfc448fdf886c0165cf3e525fef2c9e3e080b9804e8117b9694
LIBS="context filesystem interprocess process asio"
B=$OUT/src/boost-1.88.0

boost_fetch () {
  local file=$OUT/dl/${URL##*/} d
  [ -f "$file" ] || curl -sSfL --retry 3 --max-time 900 -o "$file" "$URL"
  echo "$SUM  $file" | sha256sum -c - > /dev/null || exit 1
  [ -f "$OUT/src/.boost" ] || { tar xzf "$file" -C "$OUT/src" && touch "$OUT/src/.boost"; }
  # One include folder, as an installed Boost has it.
  if [ ! -f "$OUT/include/.done" ]; then
    mkdir -p "$OUT/include"
    for d in "$B"/libs/*/include "$B"/libs/numeric/*/include; do [ ! -d "$d" ] || cp -r "$d/." "$OUT/include/"; done
    touch "$OUT/include/.done"
  fi
  chmod -R a+rX "$OUT"
}

# The tests of a library, a line each: name|sources under libs/<lib>/|compiler flags
list () {
  local t v4=-DBOOST_FILESYSTEM_VERSION=4 v3=-DBOOST_FILESYSTEM_VERSION=3
  case $1 in
    context) for t in invoke apply callcc fiber; do echo "$t|test/test_$t.cpp|"; done ;;
    filesystem)
      for t in config_info convenience_test fstream_test cstdio_test large_file_support_test locale_info operations_test path_test path_unit_test relative_test copy_test quick foreach_test; do
        echo "$t|test/$t.cpp|$v4"; done
      for t in operations_test path_test path_unit_test deprecated_test; do echo "${t}_v3|test/$t.cpp|$v3"; done
      echo "operations_unit_test|test/operations_unit_test.cpp|$v4"; echo "odr|test/odr1_test.cpp test/odr2_test.cpp|"
      echo "issue_70_71|test/issues/70-71-copy.cpp|$v4" ;;
    interprocess) for t in "$B"/libs/interprocess/test/*_test.cpp; do t=$(basename "$t" .cpp); case $t in *windows*) ;; *) echo "$t|test/$t.cpp|" ;; esac; done ;;
    process) for t in utf8 cstring_ref environment shell pid process; do echo "$t|test/v2/$t.cpp test/v2/test_impl.cpp|-DBOOST_PROCESS_V2_SEPARATE_COMPILATION=1 -DBOOST_ASIO_NO_DEPRECATED"; done ;;
    asio) for t in "$B"/libs/asio/test/*.cpp "$B"/libs/asio/test/{ip,posix,local,generic}/*.cpp; do
        [ -f "$t" ] || continue; t=${t#"$B"/libs/asio/test/}; t=${t%.cpp}
        case $t in *windows*) ;; *) echo "${t//\//_}|test/$t.cpp|" ;; esac; done ;;
  esac
}
# The compiled parts of Boost a library's tests are linked with.
parts () {
  case $1 in
    context) echo "libs/context/src/{continuation,fiber}.cpp libs/context/src/posix/stack_traits.cpp libs/test/src/{[!c]*,compiler_log_formatter}.cpp" ;;
    filesystem) echo "libs/filesystem/src/*.cpp libs/atomic/src/lock_pool.cpp libs/test/src/{[!c]*,compiler_log_formatter}.cpp" ;;
    process) echo "libs/process/src/{*,posix/*,ext/*}.cpp libs/process/src/detail/{environment_posix,last_error,throw_error,utf8}.cpp libs/filesystem/src/*.cpp libs/atomic/src/lock_pool.cpp libs/test/src/{[!c]*,compiler_log_formatter}.cpp" ;;
  esac
}
FLAGS_COMMON="-std=c++20 -O1 -w -DBOOST_ALL_NO_LIB -DBOOST_USE_UCONTEXT -DBOOST_FILESYSTEM_STATIC_LINK -DBOOST_ATOMIC_STATIC_LINK"

compiler () { # compiler <side> <lib>: sets CXX, AR and LINK
  if [ $1 = linux ]; then CXX=c++ AR=ar LINK="-lpthread -lrt"; return; fi
  . "$OUT/wasm-env.sh"; AR=llvm-ar LINK=-lpthread
  # Flags, not patches. Boost.Filesystem takes every __wasm for classic WASI, which has no current folder, statvfs or
  # canonical(). clang 19 and later refuse a construct of Boost 1.88's interprocess unless told not to.
  CXX="wasix++ -U__wasm -Wno-missing-template-arg-list-after-template-kw"
  if [ $2 = process ]; then export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_RUN_WASM_OPT=yes
  else export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_RUN_WASM_OPT=no; fi
}

library () { # library <side> <lib>: the archive $OUT/boost-<side>/<lib>.a, when the library has compiled parts
  local dir=$OUT/boost-$1 f n=0; mkdir -p "$dir/$2"
  [ -f "$dir/$2.a" ] || [ -z "$(parts $2)" ] && return 0
  compiler $1 $2
  for f in $(cd "$B" && eval ls $(parts $2) 2> /dev/null); do
    n=$((n + 1)); ( $CXX $FLAGS_COMMON -I"$OUT/include" -I"$B/${f%/*}" -c "$B/$f" -o "$dir/$2/$n.o" || echo "$f does not build" ) >> "$dir/$2.log" 2>&1
  done
  [ $n = 0 ] || $AR rcs "$dir/$2.a" "$dir/$2"/*.o
}

one () { # one <side> <lib> <name|sources|flags>
  local side=$1 lib=$2 name sources flags work s src="" lib_a args="" status=0
  IFS='|' read -r name sources flags <<< "$3"
  work=$OUT/boost-$side/work/$lib-$name; rm -rf "$work"; mkdir -p "$work/tmp"
  for s in $sources; do src="$src $B/libs/$lib/$s"; done
  lib_a=$OUT/boost-$side/$lib.a; [ -f "$lib_a" ] || lib_a=
  compiler $side $lib
  timeout -k 5 600 $CXX $FLAGS_COMMON $flags -I"$OUT/include" -I"$B/libs/$lib/test" $src $lib_a $LINK -o "$work/program" > "$work/build.log" 2>&1 || { echo "BUILD $lib-$name"; return; }
  case $lib/$name in process/pid|process/process)
    args="--log_level=all --catch_system_errors=no -- ./target"
    timeout -k 5 600 $CXX $FLAGS_COMMON -I"$OUT/include" "$B/libs/process/test/v2/target.cpp" $lib_a $LINK -o "$work/target" >> "$work/build.log" 2>&1 || { echo "BUILD $lib-$name"; return; } ;;
  esac
  chmod -R a+rwX "$work"
  if [ $side = linux ]; then sandbox "$work" sh -c "exec timeout -k 5 90 ./program $args" > "$work/run.log" 2>&1 || status=$?
  else sandbox "$work" sh -c "HOSTRUN_ROOT='$work' HOSTRUN_SECONDS=150 SHIM='$SHIM' exec timeout -k 5 170 '$HERE/hostrun' ./program $args" > "$work/run.log" 2>&1 || status=$?; fi
  if [ $status = 0 ]; then echo "PASS $lib-$name"; rm -f "$work/program" "$work/target"; else echo "FAIL $lib-$name $status"; fi
}

tests () { # tests <linux|host> <lib...>
  local side=$1 lib name line; shift
  boost_fetch; mkdir -p "$OUT/boost-$side/work"
  [ $side = linux ] || { wasm_env_file; chmod -R a+rX "$OUT"; }
  for lib in ${@:-$LIBS}; do
    library $side $lib
    # On the host, only the tests this computer passes.
    list $lib | while IFS= read -r line; do name=$lib-${line%%|*}
        [ $side = linux ] || grep -q "^PASS $name\$" "$OUT/boost-linux/result-$lib" || continue; echo "$line"; done |
      xargs -r -d '\n' -I{} -P "$JOBS" bash "$SELF" one $side $lib '{}' | tee "$OUT/boost-$side/result-$lib"
    echo "$side $lib: $(grep -c '^PASS' "$OUT/boost-$side/result-$lib") of $(wc -l < "$OUT/boost-$side/result-$lib")"
  done
}
SELF=$(cd "$(dirname "$0")" && pwd)/${0##*/}
# One test, for the parallel runs above.
if [ "${1:-}" = one ]; then shift; one "$@"; exit 0; fi
linux () { boost_fetch; }
wasm () { boost_fetch; wasm_env_file; }
test_linux () { tests linux "$@"; }
test_host () { tests host "$@"; }
steps "$@"
