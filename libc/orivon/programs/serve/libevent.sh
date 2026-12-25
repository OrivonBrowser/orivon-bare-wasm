#!/bin/bash
# libevent 2.1.12 and its regression program.
NAME=libevent URL=https://github.com/libevent/libevent/releases/download/release-2.1.12-stable/libevent-2.1.12-stable.tar.gz KIND=fork
SUM=92e6de1be9ec176428fd2367677e61ceffc2ee1cb119035037a27d346b0403bb
. "$(dirname "$0")/lib.sh"
build () { mkdir -p "$CACHE/$NAME/$1/out" && cd "$CACHE/$NAME/$1/out" && ${2:-} ../configure --disable-openssl --disable-shared && make -j "$JOBS" && make -j "$JOBS" test/regress; }
linux () { unpack linux && build linux; }
host () { unpack host && kit_env && build host orivon-configure; }
test_linux () { cd "$CACHE/$NAME/linux/out" && timeout -k 5 900 test/regress; }
test_host () { mkdir -p "$CACHE/$NAME/root/tmp" && cd "$CACHE/$NAME" && wasm 900 root host/out/test/regress; }
recipe "$@"
