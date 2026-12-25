#!/bin/bash
# Tcl 8.6.16, which SQLite's test program is built on, and its own test suite.
NAME=tcl URL=https://prdownloads.sourceforge.net/tcl/tcl8.6.16-src.tar.gz KIND=fork
SUM=91cb8fa61771c63c262efb553059b7c7ad6757afa5857af6265e4b0bdc2a14a5
. "$(dirname "$0")/lib.sh"
linux () { unpack linux && cd "$CACHE/$NAME/linux/unix" && ./configure --disable-shared && make -j "$JOBS" tcltest; }
host () { unpack host && wasm_env && cd "$CACHE/$NAME/host/unix" && ./configure --host=wasm32-unknown-linux-musl --disable-shared --prefix="$WASM_DEPS" && make -j "$JOBS" SHLIB_CFLAGS= BUILD_DLTEST= tcltest && make -j "$JOBS" SHLIB_CFLAGS= install-binaries install-headers install-libraries; }
test_linux () { :; }
test_host () { :; }
recipe "$@"
