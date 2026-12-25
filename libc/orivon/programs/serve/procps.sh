#!/bin/bash
# procps-ng 4.0.4 with top and watch over the ncurses of programs/term/ncurses.sh, static. NCURSES names the installed
# ncurses for the host (build/programs/ncurses-wasm/install without it).
NAME=procps URL=http://archive.ubuntu.com/ubuntu/pool/main/p/procps/procps_4.0.4.orig.tar.xz KIND=fork
SUM=22870d6feb2478adb617ce4f09a787addaf2d260c5a8aa7b17d889a962c5e42e
. "$(dirname "$0")/lib.sh"
NCURSES=${NCURSES:-$ROOT/build/programs/ncurses-wasm/install}
OPTS="--disable-nls --disable-shared --without-systemd --disable-w --enable-watch8bit"
linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./configure $OPTS && make -j "$JOBS"; }
# GAPS: configure runs without wasm-opt, which cannot read its link probes in the build with fork.
# pmap takes a table of its own below address 0x8000 for a mistake, so the data starts past it, as it does on Linux.
host () {
  unpack host && wasm_env && mkdir -p "$CACHE/$NAME/include" && ln -sfn "$NCURSES/include" "$CACHE/$NAME/include/ncursesw" && cd "$CACHE/$NAME/host" &&
    export LDFLAGS=-Wl,--global-base=65536 NCURSES_CFLAGS="-I$NCURSES/include -I$CACHE/$NAME/include" NCURSES_LIBS="$NCURSES/lib/libncursesw.a" &&
    WASIXCC_RUN_WASM_OPT=no ./configure --host=wasm32-linux-musl CC="$CC -D__linux__" $OPTS ac_cv_func_malloc_0_nonnull=yes ac_cv_func_realloc_0_nonnull=yes &&
    make -k -j "$JOBS"
}
test_linux () { :; }
test_host () { :; }
recipe "$@"
