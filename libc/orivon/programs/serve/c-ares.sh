#!/bin/bash
# c-ares 1.34.5: the library, its tools (adig, ahost) and its test program, which needs GoogleTest, built here first.
NAME=c-ares URL=https://github.com/c-ares/c-ares/releases/download/v1.34.5/c-ares-1.34.5.tar.gz KIND=eh
SUM=7d935790e9af081c25c495fd13c2cfcda4792983418e96358ef6e7320ee06346
GTEST_URL=https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.15.2
GTEST_SUM=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
. "$(dirname "$0")/lib.sh"
fetch_all () {
  fetch && { [ -f "$CACHE/dl/googletest.tgz" ] || curl -fsSL -o "$CACHE/dl/googletest.tgz" "$GTEST_URL"; } &&
    echo "$GTEST_SUM  $CACHE/dl/googletest.tgz" | sha256sum -c --status
}
# build <side> [cmake option...]: GoogleTest into the side's own prefix, then c-ares against it.
build () {
  local side=$1; shift
  local dir=$CACHE/$NAME/$side
  mkdir -p "$dir/gtest" && tar xf "$CACHE/dl/googletest.tgz" --strip-components=1 -C "$dir/gtest" &&
  cmake -S "$dir/gtest" -B "$dir/gtest/out" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$dir/deps" "$@" &&
  cmake --build "$dir/gtest/out" -j "$JOBS" && cmake --install "$dir/gtest/out" &&
  cmake -S "$dir" -B "$dir/out" -DCMAKE_BUILD_TYPE=Release -DCARES_STATIC=ON -DCARES_SHARED=OFF -DCARES_BUILD_TESTS=ON -DCMAKE_PREFIX_PATH="$dir/deps" "$@" &&
  cmake --build "$dir/out" -j "$JOBS"
}
linux () { unpack linux && build linux; }
# The build with exceptions has no fork, and a GoogleTest that knows it is on Linux compiles death tests, which fork.
# Without its file system GoogleTest has none.
host () { unpack host && wasm_env && build host -DCMAKE_TOOLCHAIN_FILE="$HERE/wasix.cmake" -DCMAKE_CXX_FLAGS=-DGTEST_HAS_FILE_SYSTEM=0; }
# The tests that ask the machine's own name servers on the network are left out, on both sides.
FILTER='-*Live*'
test_linux () { cd "$CACHE/$NAME/linux/out" && timeout -k 5 600 ./bin/arestest --gtest_filter="$FILTER"; }
test_host () { mkdir -p "$CACHE/$NAME/root/tmp" && cd "$CACHE/$NAME" && wasm 900 root host/out/bin/arestest --gtest_filter="$FILTER"; }
if [ "${1:-fetch}" = fetch ] && [ -z "${IN_SANDBOX:-}" ]; then fetch_all || exit 1; [ $# = 0 ] && set -- linux host test-linux test-host || shift; [ $# = 0 ] && exit 0; fi
recipe "$@"
