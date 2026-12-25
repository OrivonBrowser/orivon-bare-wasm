#!/bin/bash
# Redis 7.4.1 and its test suite (runtest, over Tcl), with the server, client and tools run on the host.
NAME=redis KIND=fork
URL=https://codeload.github.com/redis/redis/tar.gz/refs/tags/7.4.1
SUM=e85fd212307c8b453ae9361e882b6c1cefcc6a988a6f135faf7ef770a13bb05d
# shellcheck source=../serve-net/lib.sh
. "$(dirname "$0")/../serve-net/lib.sh"
PROGRAMS="redis-server redis-cli redis-benchmark redis-check-aof redis-check-rdb redis-sentinel"
BUILD="MALLOC=libc OPTIMIZATION=-O2"
linux () { unpack linux && make -C "$CACHE/$NAME/linux" -j "$JOBS" $BUILD; }
host () { unpack host && wasm_env && make -C "$CACHE/$NAME/host" -j "$JOBS" $BUILD CC="$CC" AR="$AR" RANLIB="$RANLIB" USE_SYSTEMD=no uname_M=wasm32; }
# The suite starts, signals and reads back its servers, so each has this computer's process number.
runtest () {
  local dir=$CACHE/$NAME/$1; shift
  cd "$dir" && timeout -k 5 "${LIMIT:-7200}" ./runtest --clients "${CLIENTS:-2}" --no-latency --timeout 2400 "$@"
}
test_linux () { runtest linux ${TESTS:-}; }
before_test_host () { mirrored; }
test_host () {
  local dir=$CACHE/$NAME/host name
  mirrored
  (cd "$dir/src" && for name in $PROGRAMS; do [ -f "$name.wasm" ] || [ -L "$name" ] || bash "$HERE/as-linux.sh" "$MIRROR" "$dir/src/$name"; done) || return 1
  export ORIVON_HOST_PROCESS=1
  runtest host ${TESTS:-}
}
recipe "$@"
