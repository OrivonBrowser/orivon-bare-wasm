#!/bin/bash
# Cairo 1.18 without a display (image, PDF, PostScript, SVG and recording surfaces; PNG; FreeType) and its own tests.
# cairo.sh linux|wasm|test-linux|test-host
. "$(dirname "$0")/common.sh"
V=1.18.0 URL=$UBUNTU/c/cairo/cairo_1.18.0.orig.tar.xz SUM=243a0736b978a33dee29f9cca7521733b78a65b5418206fef7bd1c3d4cf10b64
OPTS="-Ddefault_library=static -Dxlib=disabled -Dxcb=disabled -Dfontconfig=disabled -Dfreetype=enabled -Dpng=enabled -Dzlib=enabled -Dglib=disabled -Dspectre=disabled -Dsymbol-lookup=disabled -Dtee=enabled -Dtests=auto"
PIXMAN="-Ddefault_library=static -Dtests=disabled -Dgtk=disabled -Dlibpng=disabled"

libpng () {
  [ -f "$OUT/deps/.libpng" ] && return 0
  dep libpng libpng-1.6.44 https://codeload.github.com/pnggroup/libpng/tar.gz/refs/tags/v1.6.44 0ef5b633d0c65f780c4fced27ff832998e71478c13b45dfb6e94f23a82f64f7c
}
freetype () {
  [ -f "$OUT/deps/.freetype" ] && return 0
  wasm_env_file; tree freetype-VER-2-13-3 https://codeload.github.com/freetype/freetype/tar.gz/refs/tags/VER-2-13-3 bc5c898e4756d373e0d991bab053036c5eb2aa7c0d5c67e8662ddc6da40c4103 "$OUT/dep-freetype"
  own "$OUT/dep-freetype" "$OUT/deps"
  in_wasm "$OUT/dep-freetype" "cmake -S . -B out -DCMAKE_TOOLCHAIN_FILE=$ROOT/libc/orivon/programs/serve/wasix.cmake -DCMAKE_INSTALL_PREFIX='$OUT/deps' -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_BROTLI=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_ZLIB=ON > configure.log 2>&1 && cmake --build out -j$JOBS > make.log 2>&1 && cmake --install out > install.log 2>&1" && touch "$OUT/deps/.freetype"
}
pixman () {
  [ -f "$OUT/deps/.pixman" ] && return 0
  fetch $UBUNTU/p/pixman/pixman_0.42.2.orig.tar.gz ea1480efada2fd948bc75366f7c349e1c96d3297d09a3fe62626e38e234a625e
  meson_wasm pixman pixman-0.42.2 $PIXMAN --prefix="$OUT/deps" || return 1
  own "$OUT/deps"; in_wasm "$OUT/pixman-wasm" "meson install -C build --no-rebuild > install.log 2>&1" && touch "$OUT/deps/.pixman"
}
linux () { fetch $URL $SUM; meson_linux cairo cairo-$V $OPTS; }
wasm () { wasm_env_file; zlib; libpng; freetype; pixman; fetch $URL $SUM; meson_wasm cairo cairo-$V $OPTS; }
# The suite draws every test on the image surface and compares with its reference pictures.
RUN="CAIRO_TEST_TARGET=image CAIRO_TEST_MODE=foreground"
test_linux () { sandbox "$OUT/cairo-linux/build/test" sh -c "$RUN timeout -k 5 1500 ./cairo-test-suite $* > ../../test.log 2>&1"; tail -12 "$OUT/cairo-linux/test.log"; }
test_host () {
  local dir=$OUT/cairo-wasm; host_env "$dir"; wasm_env_file; own "$dir"
  in_wasm "$dir/build/test" "export HOSTRUN_ROOT='$dir' SHIM='$SHIM' HOSTRUN_SECONDS=1500 $RUN; '$HERE/hostrun' ./cairo-test-suite $* > ../../test.log 2>&1"; tail -12 "$dir/test.log"
}
steps "$@"
