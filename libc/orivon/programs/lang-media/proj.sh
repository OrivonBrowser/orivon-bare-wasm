#!/bin/bash
# PROJ 9.6.2 and its tests, with SQLite (its database) and googletest built first.
NAME=proj URL=https://codeload.github.com/OSGeo/PROJ/tar.gz/refs/tags/9.6.2
SUM=58dc7a024b583ca439cc87ad392b15a5949df63c6224e18ca8e0ba61b585a944
SQLITE=https://codeload.github.com/sqlite/sqlite/tar.gz/refs/tags/version-3.50.4 SQLITE_SUM=74ed9d2e5930d79564d92b838a61f943a9df01403b51f479fb64ce9aa5dca70d
. "$(dirname "$0")/common.sh"
eval "fetch_source () $(declare -f fetch | sed 1d)"
fetch () { fetch_source && gtest_fetch && sqlite_fetch; }
sqlite_fetch () { [ -f "$CACHE/dl/sqlite.tgz" ] || curl -fsSL -o "$CACHE/dl/sqlite.tgz" "$SQLITE"; echo "$SQLITE_SUM  $CACHE/dl/sqlite.tgz" | sha256sum -c --status; }
OPTS="-DENABLE_TIFF=OFF -DENABLE_CURL=OFF -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=ON -DBUILD_PROJSYNC=OFF"
linux () {
  tree "$L" && cmake -G Ninja -S "$L" -B "$L/build" -DCMAKE_BUILD_TYPE=Release $OPTS -DUSE_EXTERNAL_GTEST=ON &&
  cmake --build "$L/build" -j "$JOBS"
}
host () {
  tree "$W/src" && wasm_env && deps || return 1
  wasm_cmake -S "$W/src" -B "$W/build" $OPTS -DEXE_SQLITE3="$(command -v sqlite3)" -DUSE_EXTERNAL_GTEST=ON -DCMAKE_CXX_FLAGS="-U__linux__ -DGTEST_HAS_PTHREAD=1" || return 1
  # test_fork needs fork, which only the build with fork has: everything else is built past it.
  cmake --build "$W/build" -j "$JOBS" -- -k 0; [ -x "$W/build/bin/projinfo" ]
}
deps () {
  [ -f "$DEPS/lib/libsqlite3.a" ] || { mkdir -p "$W/sqlite" && tar xf "$CACHE/dl/sqlite.tgz" --strip-components=1 -C "$W/sqlite" && cd "$W/sqlite" &&
    CC=cc ./configure && CC=cc make sqlite3.c && wasixcc -O2 -c sqlite3.c -o sqlite3.o && mkdir -p "$DEPS/lib" "$DEPS/include" &&
    llvm-ar rcs "$DEPS/lib/libsqlite3.a" sqlite3.o && cp sqlite3.h sqlite3ext.h "$DEPS/include/"; } || return 1
  [ -f "$DEPS/lib/libgtest.a" ] || { wasm_cmake -S "$CACHE/gtest/src" -B "$W/gtest" -DCMAKE_CXX_FLAGS="-U__linux__ -DGTEST_HAS_PTHREAD=1" -DCMAKE_INSTALL_PREFIX="$DEPS" -DCMAKE_INSTALL_LIBDIR=lib && cmake --build "$W/gtest" -j "$JOBS" && cmake --install "$W/gtest"; }
}
test_linux () { ctest --test-dir "$L/build" -j "$JOBS" --timeout 600 --output-on-failure ${ONLY:-}; }
# PROJ needs C++ exceptions, and GoogleTest built as for Linux calls fork(), which that build has not: the two are
# built as for another system.
# Its tests name the programs by their paths, and its C++ suite takes many minutes.
test_host () { wasm_env && wrap "$W/build/bin" && HOSTRUN_SECONDS=2400 ctest --test-dir "$W/build" -j "$JOBS" --timeout 2400 --output-on-failure ${ONLY:-}; }
recipe "$@"
