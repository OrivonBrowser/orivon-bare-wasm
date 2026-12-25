#!/bin/bash
# zlib-ng 2.2.4, by its CMake build and ctest (which fetches googletest: given here as a source tree).
# Its C++ tests are GoogleTest's, built with exceptions. GoogleTest built as for Linux also calls fork(), which that
# build has not, so the C++ tests are built as for another system.
NAME=zlib-ng URL=https://codeload.github.com/zlib-ng/zlib-ng/tar.gz/refs/tags/2.2.4
SUM=a73343c3093e5cdc50d9377997c3815b878fd110bf6511c2c7759f2afb90f5a3
. "$(dirname "$0")/common.sh"
eval "fetch_source () $(declare -f fetch | sed 1d)"
fetch () { fetch_source && gtest_fetch; }
OPTS="-DWITH_GTEST=ON -DWITH_BENCHMARKS=OFF -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$CACHE/gtest/src -DBUILD_SHARED_LIBS=OFF"
linux () { tree "$L" && cmake -G Ninja -S "$L" -B "$L/build" -DCMAKE_BUILD_TYPE=Release $OPTS && cmake --build "$L/build" -j "$JOBS"; }
host () {
  tree "$W/src" && wasm_env && wasm_cmake -S "$W/src" -B "$W/build" $OPTS -DCMAKE_CXX_FLAGS=-U__linux__ && cmake --build "$W/build" -j "$JOBS" || return 1
  # Its own configure script must also answer by itself.
  rm -rf "$W/conf"; cp -a "$W/src" "$W/conf"; cd "$W/conf" && CHOST=wasm32-wasi ./configure --static --zlib-compat --prefix="$DEPS" && make -j "$JOBS" libz.a && make install
}
test_linux () { ctest --test-dir "$L/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
test_host () { wasm_env && ctest --test-dir "$W/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
recipe "$@"
