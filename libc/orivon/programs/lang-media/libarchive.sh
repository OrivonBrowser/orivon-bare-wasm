#!/bin/bash
# libarchive 3.8.1 with bsdtar, bsdcpio, bsdcat and bsdunzip, and its tests. Its filters can run another program, so it is
# built with fork.
NAME=libarchive URL=https://codeload.github.com/libarchive/libarchive/tar.gz/refs/tags/v3.8.1 KIND=fork
SUM=ad5dfe0d9a5999494c445b9bc3271d84160950bb1790cf892fb132f563d036b6
. "$(dirname "$0")/common.sh"
eval "fetch_source () $(declare -f fetch | sed 1d)"
fetch () { fetch_source && zlib_fetch; }
OPTS="-DENABLE_TEST=ON -DENABLE_WERROR=OFF"
# All but the shared library, which this build of ours cannot link.
TARGETS="archive_static bsdtar bsdcpio bsdcat bsdunzip libarchive_test bsdtar_test bsdcpio_test bsdcat_test bsdunzip_test"
linux () { tree "$L" && cmake -G Ninja -S "$L" -B "$L/build" -DCMAKE_BUILD_TYPE=Release $OPTS && cmake --build "$L/build" -j "$JOBS"; }
host () { tree "$W/src" && wasm_env && zlib_dep && WASIXCC_RUN_WASM_OPT=no wasm_cmake -S "$W/src" -B "$W/build" $OPTS && cmake --build "$W/build" -j "$JOBS" --target $TARGETS; }
test_linux () { ctest --test-dir "$L/build" -j "$JOBS" --timeout 300 --output-on-failure ${ONLY:-}; }
test_host () { wasm_env && ctest --test-dir "$W/build" -j "$JOBS" --timeout 300 --output-on-failure ${ONLY:-}; }
recipe "$@"
