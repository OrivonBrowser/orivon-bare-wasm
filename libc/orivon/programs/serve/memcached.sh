#!/bin/bash
# memcached 1.6.39 and its test suite (testapp and t/*.t), over the libevent built by libevent.sh.
NAME=memcached URL=https://codeload.github.com/memcached/memcached/tar.gz/refs/tags/1.6.39 KIND=fork
SUM=da7dc3dbcd4ccb25546eb74f54bc54b342feaa3ded2da3fc0ddd19f6b15b5b8e
. "$(dirname "$0")/../serve-net/lib.sh"
# autogen.sh reads the version from git, which an archive has not: it is written after.
generate () { cd "$CACHE/$NAME/$1" && { [ -f configure ] || { sh autogen.sh && echo 'm4_define([VERSION_NUMBER], [1.6.39])' > version.m4 && autoreconf -f; }; }; }
build () { make -j "$JOBS" memcached memcached-debug sizes testapp timedrun; }
linux () { unpack linux && generate linux && ./configure --disable-docs --disable-coverage && build; }
host () {
  unpack host && generate host || return 1
  (kit_env && make -C "$CACHE/libevent/host/out" install prefix="$WASM_DEPS" > /dev/null) || return 1
  wasm_env && ./configure --host=wasm32-wasi --disable-docs --disable-coverage --with-libevent="$WASM_DEPS" && build
}
suite () { cd "$CACHE/$NAME/$1" && timeout -k 5 "${LIMIT:-3600}" prove -j "${TEST_JOBS:-1}" t/; }
test_linux () { cd "$CACHE/$NAME/linux" && ./testapp; suite linux; }
before_test_host () { mirrored; }
test_host () {
  local dir=$CACHE/$NAME/host p
  mirrored
  # timedrun only starts and times out the server: it is this computer's own.
  cp "$CACHE/$NAME/linux/timedrun" "$dir/timedrun"
  export ORIVON_HOST_PROCESS=1
  # testapp starts the server by execv from inside the guest, so it runs while the server beside it is still the wasm file.
  for p in memcached memcached-debug; do [ ! -f "$dir/$p.wasm" ] || mv "$dir/$p.wasm" "$dir/$p"; done
  bash "$HERE/as-linux.sh" "$MIRROR" "$dir/testapp" && (cd "$dir" && ./testapp)
  for p in memcached memcached-debug sizes; do bash "$HERE/as-linux.sh" "$MIRROR" "$dir/$p" || return 1; done
  suite host
}
recipe "$@"
