#!/bin/bash
# GoogleTest 1.15.2 and its own tests, GoogleMock's among them. Its death tests call fork(), which a build with C++
# exceptions has not, so it is built with fork, without exceptions.
NAME=googletest KIND=fork URL=https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.15.2
SUM=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926
. "$(dirname "$0")/common.sh"
OPTS="-Dgtest_build_tests=ON -Dgmock_build_tests=ON -DBUILD_SHARED_LIBS=OFF"
linux () { tree "$L" && cmake -G Ninja -S "$L" -B "$L/build" -DCMAKE_BUILD_TYPE=Release $OPTS && cmake --build "$L/build" -j "$JOBS"; }
host () { tree "$W/src" && wasm_env && wasm_cmake -S "$W/src" -B "$W/build" $OPTS && cmake --build "$W/build" -j "$JOBS" -- -k 0; }
test_linux () { ctest --test-dir "$L/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
# Its Python tests start the programs by their paths.
test_host () { wasm_env && wrap "$W/build" "$W/build/googletest" "$W/build/googlemock" && ctest --test-dir "$W/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
recipe "$@"
