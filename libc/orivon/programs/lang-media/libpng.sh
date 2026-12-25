#!/bin/bash
# libpng 1.6.44 and its ctest suite (pngtest, pngvalid, pngstest and the unknown-chunk tests), with zlib built first.
NAME=libpng KIND=pic URL=https://codeload.github.com/pnggroup/libpng/tar.gz/refs/tags/v1.6.44
SUM=0ef5b633d0c65f780c4fced27ff832998e71478c13b45dfb6e94f23a82f64f7c
. "$(dirname "$0")/common.sh"
# Its tests are added only for the shared library, and they start their programs from a script, not through an emulator.
OPTS="-DPNG_SHARED=ON -DPNG_TESTS=ON"
eval "fetch_source () $(declare -f fetch | sed 1d)"
fetch () { fetch_source && zlib_fetch; }
linux () { tree "$L" && cmake -G Ninja -S "$L" -B "$L/build" -DCMAKE_BUILD_TYPE=Release $OPTS && cmake --build "$L/build" -j "$JOBS"; }
host () { tree "$W/src" && wasm_env && zlib_dep && wasm_cmake -S "$W/src" -B "$W/build" $OPTS -DCMAKE_SKIP_RPATH=OFF -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH="$W/build" && cmake --build "$W/build" -j "$JOBS"; }
test_linux () { ctest --test-dir "$L/build" -j "$JOBS" --timeout 900 --output-on-failure ${ONLY:-}; }
test_host () { wasm_env && wrap "$W/build" && ctest --test-dir "$W/build" -j "$JOBS" --timeout 900 --output-on-failure ${ONLY:-}; }
recipe "$@"
