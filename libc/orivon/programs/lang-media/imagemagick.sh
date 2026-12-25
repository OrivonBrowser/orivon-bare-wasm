#!/bin/bash
# ImageMagick 7.1.1-47 and `make check`, with no delegate library. Its delegates start programs with fork; Magick++
# needs C++ exceptions, which the build with fork has not, so it is left out.
NAME=imagemagick KIND=fork URL=https://codeload.github.com/ImageMagick/ImageMagick/tar.gz/refs/tags/7.1.1-47
SUM=818e21a248986f15a6ba0221ab3ccbaed3d3abee4a6feb4609c6f2432a30d7ed
. "$(dirname "$0")/common.sh"
OPTS="--disable-shared --enable-static --without-x --disable-openmp --without-modules --without-magick-plus-plus"
linux () { tree "$L" && cd "$L" && ./configure $OPTS && make -j "$JOBS"; }
host () { tree "$W/src" && wasm_env && cd "$W/src" && WASIXCC_RUN_WASM_OPT=no ./configure --host=wasm32-unknown-linux-musl --build="$(cc -dumpmachine)" $OPTS && make -j "$JOBS"; }
test_linux () { cd "$L" && make -k -j "$JOBS" check; }
# The tests are shell scripts around the programs they build: each program is moved aside and a script put in its place.
test_host () {
  wasm_env; cd "$W/src" || return 1
  make -k -j "$JOBS" check TESTS=
  wrap utilities tests Magick++/tests Magick++/demo
  # Some of its tests run for many minutes.
  HOSTRUN_SECONDS=1800 make -k -j "$JOBS" check ${TESTS:+TESTS="$TESTS"}
}
recipe "$@"
