#!/bin/bash
# util-linux 2.40.2 with its default programs, static. No Python bindings, no
# ncurses and no liblastlog2 (SQLite): none is in the sysroot.
NAME=util-linux URL=https://codeload.github.com/util-linux/util-linux/tar.gz/refs/tags/v2.40.2 KIND=fork
SUM=8e5f5de12d1b02d44e2511e5f2c6c36236a5331b1cd915c2f7e8868bac677ace
. "$(dirname "$0")/lib.sh"
OPTS="--disable-nls --disable-shared --without-python --without-ncursesw --without-ncurses --without-tinfo --disable-liblastlog2"
linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./autogen.sh && ./configure $OPTS && make -j "$JOBS" && make -j "$JOBS" check-programs; }
# GAPS: configure's link probes call functions by another type, which the fork build's wasm-opt cannot read.
host () { unpack host && wasm_env && cd "$CACHE/$NAME/host" && ./autogen.sh && PKG_CONFIG_LIBDIR=/nonexistent WASIXCC_RUN_WASM_OPT=no ./configure --host=wasm32-linux-musl CC="$CC" $OPTS && make -k -j "$JOBS" && make -k -j "$JOBS" check-programs; }
test_linux () { :; }
test_host () { :; }
recipe "$@"
