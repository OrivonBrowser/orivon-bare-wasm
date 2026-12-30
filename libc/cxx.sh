#!/bin/bash
# cxx.sh <sysroot> <eh|fork|pic|forkpic|forkeh|forkpiceh>: builds libc++ and libc++abi from LLVM's sources, those of the toolchain's
# compiler, with this library's headers, and puts them and their headers in the sysroot. Both build scripts run it.
#  - A module of a program with shared libraries has its own copy of a type's description where Linux has one for all, so
#    types are told apart by name (libc/cxx/typeinfo.patch). The toolchain's compares addresses, and its dynamic_cast to
#    another base then answers null.
#  - std::array's and std::string_view's iterators are pointers, as with libstdc++: programs take one for a pointer. The
#    archive holds no function of either, so only the headers say which.
#  - A wait for a condition variable is no noexcept, as with libstdc++ (libc/cxx/ends.patch): a thread cancelled in one unwinds, and
#    a catch (...) takes what is not C++'s, as the end of a thread is. A wait for a semaphore, an atomic, a future or a timed or shared
#    mutex is no cancellation point, as there, though made of one.
#  - A static object of a function and std::call_once are initialised by the C library (orivon/fork/top/initialisers.c, libc/cxx/once.patch): a
#    forked child runs again what another thread was initialising, where libc++ waits for that thread for ever.
#  - eh and pic have exceptions and use the toolchain's unwinder. fork and forkpic have none: asyncify, which gives a
#    program fork(), cannot rewrite a function that catches.
#  - forkeh and forkpiceh are the builds with fork and exceptions: the calls inside a try go out to the host, and the
#    runtime is libc/orivon/eh's.
# A build of a kind is made again only when this script, the compiler's wrapper, the patch, the runtime or a C header of the sysroot is newer than it.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd); sysroot=$(cd "$1" && pwd); kind=$2; lib=$sysroot/lib/wasm32-wasi
TAG=llvmorg-21.1.2
SUM=3201cd0203b77a82e5052177335e9b0a9c6f3b9647cdc540f48022fb8977a91a
FILESYSTEM="directory_entry directory_iterator filesystem_clock filesystem_error operations path"
BW_TOOLS=${BW_TOOLS:-$ROOT/tools}; export PATH="$BW_TOOLS/bin:$BW_TOOLS/llvm/bin:$PATH"
src=$ROOT/build/llvm/$TAG build=$ROOT/build/llvm/$kind
mkdir -p "$ROOT/build/llvm"
# One at a time: two kinds built side by side share the sources.
exec 9> "$ROOT/build/llvm/lock"; flock 9
if [ ! -f "$src/.prepared" ]; then
  rm -rf "$src"; mkdir -p "$src"
  curl -sSfL --retry 3 "https://codeload.github.com/llvm/llvm-project/tar.gz/refs/tags/$TAG" |
    tar xz -C "$src" --strip-components=1 --wildcards '*/libcxx/*' '*/libcxxabi/*' '*/runtimes/*' '*/cmake/*' '*/llvm/utils/llvm-lit/*' '*/libc/*'
  got=$(cd "$src" && find libcxx/src libcxx/include libcxxabi/src libcxxabi/include -type f | LC_ALL=C sort | tr '\n' '\0' | xargs -0 cat | sha256sum | cut -d' ' -f1)
  [ "$got" = "$SUM" ] || { echo "cxx: the libc++ sources are not the pinned ones" >&2; exit 1; }
  patch -s -d "$src" -p1 < "$ROOT/libc/cxx/typeinfo.patch"
  # As predefines/cxx.sh mends the toolchain's: a 32-bit wait word only on a real Linux.
  sed -i 's/^#if defined(__linux__) || /#if (defined(__linux__) \&\& !defined(__wasi__)) || /' "$src/libcxx/include/__atomic/contention_t.h"
  touch "$src/.prepared"
fi
# Beside the preparation, which a tree prepared earlier does not do again.
grep -q __orivon_no_cancel "$src/libcxx/include/__thread/support/pthread.h" || patch -s -d "$src" -p1 < "$ROOT/libc/cxx/ends.patch"
grep -q __orivon_run_main "$src/libcxxabi/src/cxa_exception.cpp" || patch -s -d "$src" -p1 < "$ROOT/libc/cxx/terminate.patch"
grep -q __orivon_initialiser_starts "$src/libcxxabi/src/cxa_guard.cpp" || patch -s -d "$src" -p1 < "$ROOT/libc/cxx/once.patch"
exec 9>&-
flags=
case $kind in
  forkeh | forkpiceh)
    flags="-fexceptions -fcxx-exceptions -mllvm -enable-emscripten-cxx-exceptions"
    pic=OFF; [ $kind = forkeh ] || pic=ON
    set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=$([ $pic = ON ] && echo yes || echo no); eh=ON ;;
  fork) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no; eh=OFF pic=OFF ;;
  forkpic) set -- WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=yes; eh=OFF pic=ON ;;
  pic) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes; eh=ON pic=ON ;;
  eh) set -- WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no; eh=ON pic=OFF ;;
  *) echo "cxx: unknown kind $kind" >&2; exit 64 ;;
esac
# As the toolchain built its own libc++: a WASI that is not a Linux. Programs are told otherwise, and the headers agree.
export "$@" WASIXCC_SYSROOT="$sysroot" WASIXCC_RUN_WASM_OPT=no ORIVON_WASI=1 ORIVON_CXX_BUILD=1
as_wasi="-U__linux__ -U__linux -Ulinux -U__unix__ -U__unix -Uunix"
out=$build/install
if [ ! -f "$build/.built" ] || [ "$ROOT/libc/cxx.sh" -nt "$build/.built" ] || [ "$ROOT/scripts/wasixcc" -nt "$build/.built" ] || [ "$ROOT/libc/cxx/typeinfo.patch" -nt "$build/.built" ] || [ "$ROOT/libc/cxx/ends.patch" -nt "$build/.built" ] || [ "$ROOT/libc/cxx/terminate.patch" -nt "$build/.built" ] || [ "$ROOT/libc/cxx/once.patch" -nt "$build/.built" ] ||
   { [ $eh = ON ] && [ -n "$(find "$ROOT/libc/orivon/eh" -maxdepth 1 -type f -newer "$build/.built" -print -quit)" ]; } ||
   [ -n "$(find "$sysroot/include" -path "$sysroot/include/c++" -prune -o -name '*.h' -newer "$build/.built" -print -quit)" ]; then
  rm -rf "$build"; mkdir -p "$build"; started=$build/.started; touch "$started"
  off () { for o; do printf -- '-D%s=OFF ' "$o"; done; }
  # What a failed assertion says names no folder of the computer that built it.
  map="-ffile-prefix-map=$src=llvm -ffile-prefix-map=$build=llvm-build -ffile-prefix-map=$sysroot=sysroot"
  # shellcheck disable=SC2046
  cmake -S "$src/runtimes" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DLLVM_ENABLE_RUNTIMES="libcxxabi;libcxx" \
    -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_SYSTEM_PROCESSOR=wasm32 -DCMAKE_C_COMPILER=wasixcc -DCMAKE_CXX_COMPILER=wasix++ \
    -DCMAKE_AR="$BW_TOOLS/llvm/bin/llvm-ar" -DCMAKE_RANLIB="$BW_TOOLS/llvm/bin/llvm-ranlib" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_POSITION_INDEPENDENT_CODE=$pic -DCMAKE_C_FLAGS="-D_GNU_SOURCE $as_wasi $map" \
    -DCMAKE_CXX_FLAGS="-D_GNU_SOURCE $as_wasi $map $flags" \
    -DLIBCXX_ENABLE_EXCEPTIONS=$eh -DLIBCXXABI_ENABLE_EXCEPTIONS=$eh -DLIBCXX_ABI_VERSION=2 -DLIBCXX_TYPEINFO_COMPARISON_IMPLEMENTATION=2 \
    $(off LIBCXX_ENABLE_SHARED LIBCXXABI_ENABLE_SHARED LIBCXXABI_USE_LLVM_UNWINDER LIBCXX_INCLUDE_BENCHMARKS LIBCXX_INCLUDE_TESTS LIBCXXABI_INCLUDE_TESTS) \
    -DLIBCXX_HAS_MUSL_LIBC=ON -DLIBCXX_SHARED_OUTPUT_NAME=c++-none -DLIBCXXABI_SHARED_OUTPUT_NAME=c++abi-none -DLIBCXX_HAS_PTHREAD_API=ON -DLIBCXXABI_HAS_PTHREAD_API=ON \
    -DCMAKE_INSTALL_PREFIX="$out" > "$build/configure.log" 2>&1 || { tail -5 "$build/configure.log"; exit 1; }
  ninja -C "$build" -j "${JOBS:-2}" install > "$build/build.log" 2>&1 || { grep -m10 -E 'error|FAILED' "$build/build.log" | cut -c1-200; exit 1; }
  # std::filesystem holds the numbers of this library's headers, and takes the Linux way in them.
  mkdir -p "$build/filesystem"
  for part in $FILESYSTEM; do
    wasix++ $map -std=c++23 -O2 -DNDEBUG -D_LIBCPP_BUILDING_LIBRARY -w -nostdinc++ -isystem "$out/include/c++/v1" -I"$src/libcxx/src" \
      $flags $([ $pic = ON ] && echo -fPIC) -c "$src/libcxx/src/filesystem/$part.cpp" -o "$build/filesystem/$part.cpp.obj"
  done
  "$BW_TOOLS/llvm/bin/llvm-ar" rs "$out/lib/libc++.a" "$build/filesystem/"*.cpp.obj
  # What runs the destructors of a thread_local object, which libc++abi's own build leaves out of a system it takes for no Unix.
  # The C library has __cxa_thread_atexit_impl, which a weak reference would not link.
  wasix++ $map -std=c++23 -O2 -DNDEBUG -D_LIBCXXABI_BUILDING_LIBRARY -w -nostdinc++ -isystem "$out/include/c++/v1" -I"$src/libcxxabi/include" -I"$src/libcxxabi/src" \
    -DHAVE___CXA_THREAD_ATEXIT_IMPL $flags $([ $pic = ON ] && echo -fPIC) -c "$src/libcxxabi/src/cxa_thread_atexit.cpp" -o "$build/cxa_thread_atexit.cpp.obj"
  "$BW_TOOLS/llvm/bin/llvm-ar" rs "$out/lib/libc++abi.a" "$build/cxa_thread_atexit.cpp.obj"
  # What a thread's end unwinds to, and is thrown with.
  if [ $kind = eh ] || [ $kind = pic ]; then
    wasix++ $map -O2 $([ $pic = ON ] && echo -fPIC) -c "$ROOT/libc/orivon/eh/catching.cpp" -o "$build/catching.cpp.obj"
    "$BW_TOOLS/llvm/bin/llvm-ar" rs "$out/lib/libc++abi.a" "$build/catching.cpp.obj"
  fi
  [ -z "$flags" ] || bash "$ROOT/libc/orivon/eh/runtime.sh" "$src" "$out" $pic || exit 1
  # A header changed while this ran is seen by the next run.
  touch -r "$started" "$build/.built"
fi
rm -rf "$sysroot/include/c++"; mkdir -p "$sysroot/include/c++"; cp -a "$out/include/c++/." "$sysroot/include/c++/"
sed -i '/define _LIBCPP_ABI_USE_WRAP_ITER_IN_STD_\(ARRAY\|STRING_VIEW\)$/d' "$sysroot/include/c++/v1/__configuration/abi.h"
cp "$out/lib/libc++.a" "$out/lib/libc++abi.a" "$lib/"
[ ! -f "$out/lib/libc++experimental.a" ] || cp "$out/lib/libc++experimental.a" "$lib/"
# The driver names an unwinder, which nothing without exceptions calls.
# What a link of the position-independent build would take from the unwinder is in the runtime.
[ $kind != forkpiceh ] || rm -f "$lib/libunwind.a"
[ -f "$lib/libunwind.a" ] || "$BW_TOOLS/llvm/bin/llvm-ar" rcs "$lib/libunwind.a"
# Programs are not told __wasi__, which the library was built with: the headers ask for __orivon__ as well.
bash "$ROOT/libc/orivon/predefines/cxx.sh" "$sysroot" || exit 1
echo "cxx: libc++ for $kind is in $sysroot"
