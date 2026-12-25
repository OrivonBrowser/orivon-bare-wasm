#!/bin/bash
# libev 4.33, from Debian's copy of the release (the archive is the author's). It has no test program of its own.
NAME=libev URL=http://archive.ubuntu.com/ubuntu/pool/universe/libe/libev/libev_4.33.orig.tar.gz KIND=fork
SUM=507eb7b8d1015fbec5b935f34ebed15bf346bed04a11ab82b8eee848c4205aea
. "$(dirname "$0")/lib.sh"
build () { mkdir -p "$CACHE/$NAME/$1/out" && cd "$CACHE/$NAME/$1/out" && ${2:-} ../configure --disable-shared && make -j "$JOBS"; }
linux () { unpack linux && build linux; }
host () { unpack host && kit_env && build host orivon-configure; }
test_linux () { :; }
test_host () { :; }
recipe "$@"
