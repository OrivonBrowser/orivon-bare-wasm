#!/bin/bash
# libjpeg-turbo 3.1.1 and its ctest suite.
NAME=libjpeg-turbo URL=https://codeload.github.com/libjpeg-turbo/libjpeg-turbo/tar.gz/refs/tags/3.1.1
SUM=304165ae11e64ab752e9cfc07c37bfdc87abd0bfe4bc699e59f34036d9c84f72
. "$(dirname "$0")/common.sh"
linux () { tree "$L" && cmake -G Ninja -S "$L" -B "$L/build" -DCMAKE_BUILD_TYPE=Release -DENABLE_SHARED=OFF && cmake --build "$L/build" -j "$JOBS"; }
host () { tree "$W/src" && wasm_env && wasm_cmake -S "$W/src" -B "$W/build" -DENABLE_SHARED=OFF -DCMAKE_INSTALL_PREFIX="$DEPS" -DCMAKE_INSTALL_LIBDIR=lib && cmake --build "$W/build" -j "$JOBS" && cmake --install "$W/build"; }
test_linux () { ctest --test-dir "$L/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
test_host () { wasm_env && ctest --test-dir "$W/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
recipe "$@"
