#!/bin/bash
# zlib 1.3.1, which the programs below link, and its own test (the example program and a minigzip round trip).
NAME=zlib URL=https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz KIND=fork
SUM=9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
. "$(dirname "$0")/../serve-net/lib.sh"
linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./configure --static && make -j "$JOBS" libz.a example minigzip; }
host () { unpack host && wasm_env && cd "$CACHE/$NAME/host" && CHOST=wasm32-wasi ./configure --static --prefix="$WASM_DEPS" && make -j "$JOBS" libz.a example minigzip && make install; }
test_linux () { cd "$CACHE/$NAME/linux" && make teststatic; }
test_host () { SIDE=host; wrapped "$CACHE/$NAME/host" example minigzip || return 1; cd "$CACHE/$NAME/host" && make teststatic; }
recipe "$@"
