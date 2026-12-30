#!/bin/bash
# runtime.sh <LLVM sources> <libc++ install folder> <ON|OFF: position-independent>: puts the exception runtime of a build
# with fork (runtime.cpp, catching-fork.cpp) into the libc++abi that libc/cxx.sh built, in place of the personality of the other encoding.
# cxx.sh exports the compiler's settings.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); src=$1; out=$2
AR=${BW_TOOLS:?}/llvm/bin/llvm-ar
work=$out/../runtime; rm -rf "$work"; mkdir -p "$work"
# A landing pad asks by the number of its clauses, and the compiler sets no bound: up to 64 clauses.
list=; args=
for n in $(seq 0 64); do
  if [ "$n" = 0 ]; then echo 'void *__cxa_find_matching_catch_2(void) { return match(0, nullptr); }'
  else
    list="$list${list:+, }void *t$n"; args="$args${args:+, }t$n"
    echo "void *__cxa_find_matching_catch_$((n + 2))($list) { void *const types[] = {$args}; return match($n, types); }"
  fi
done > "$work/matching.inc"
tls=-ftls-model=local-exec; [ "$3" != ON ] || tls=-fPIC
# Its file and line strings name no folder of the computer that built it.
map="-ffile-prefix-map=$src=llvm -ffile-prefix-map=$HERE=orivon -ffile-prefix-map=$out=llvm-build -ffile-prefix-map=$work=llvm-build -ffile-prefix-map=${WASIXCC_SYSROOT:?}=sysroot"
for part in runtime catching-fork; do
  wasix++ $map -std=c++23 -O2 -DNDEBUG -w $tls -fexceptions -fcxx-exceptions -mllvm -enable-emscripten-cxx-exceptions -mexception-handling \
    -D_LIBCXXABI_BUILDING_LIBRARY -D_LIBCPP_ENABLE_CXX17_REMOVED_UNEXPECTED_FUNCTIONS -nostdinc++ -isystem "$out/include/c++/v1" \
    -I"$src/libcxx/src" -I"$src/libcxxabi/include" -I"$src/libcxxabi/src" -I"$work" -c "$HERE/$part.cpp" -o "$work/$part.cpp.obj"
done
"$AR" d "$out/lib/libc++abi.a" cxa_personality.cpp.obj
"$AR" rs "$out/lib/libc++abi.a" "$work/runtime.cpp.obj" "$work/catching-fork.cpp.obj"
