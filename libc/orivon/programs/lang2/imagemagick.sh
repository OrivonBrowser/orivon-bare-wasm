#!/bin/bash
# ImageMagick 7.1 and its own tests. imagemagick.sh linux|wasm|test-linux|test-host
. "$(dirname "$0")/common.sh"
V=7.1.1-47 URL=https://github.com/ImageMagick/ImageMagick/archive/refs/tags/7.1.1-47.tar.gz SUM=818e21a248986f15a6ba0221ab3ccbaed3d3abee4a6feb4609c6f2432a30d7ed
OPTS="--disable-shared --enable-static --without-perl --without-magick-plus-plus --without-x --disable-openmp --without-modules --without-jpeg --without-png --without-tiff --without-webp --without-xml --without-freetype --without-fontconfig --without-lcms --without-bzlib --without-lzma --without-zstd --without-zlib --without-heic --without-jxl --without-openjp2 --without-raqm --without-djvu --without-fftw --without-wmf --without-openexr --without-pango --without-gslib --without-zip"

linux () { tree ImageMagick-$V $URL $SUM "$OUT/im-linux"; sandbox "$OUT/im-linux" sh -c "./configure $OPTS > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/im-linux/make.log"; }
wasm () {
  wasm_env_file; tree ImageMagick-$V $URL $SUM "$OUT/im-wasm"
  in_wasm "$OUT/im-wasm" "./configure $CROSS $OPTS > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1" || first_errors "$OUT/im-wasm/make.log" "$OUT/im-wasm/configure.log"
}
summary () { grep -E '^# (TOTAL|PASS|FAIL|XFAIL|ERROR|SKIP):' "$1" | tr '\n' ' '; echo; grep -E '^FAIL:' "$1" | head -20; }
test_linux () { sandbox "$OUT/im-linux" sh -c "make -k -j$JOBS check > test.log 2>&1"; summary "$OUT/im-linux/test.log"; }
# The tests are shell scripts around the programs they build: each program is moved aside and a script put in its place.
test_host () {
  local dir=$OUT/im-wasm f; host_env "$dir"; wasm_env_file
  in_wasm "$dir" "$MAKE_WASM -k check TESTS= > test-build.log 2>&1"
  for f in $(find "$dir/utilities" "$dir/tests" -maxdepth 1 -type f -executable 2> /dev/null); do
    case $(head -c4 "$f" | od -An -tx1) in ' 00 61 73 6d') mv "$f" "$f.wasm"; printf '#!/bin/sh\nHOSTRUN_ARGV0="%s" exec "%s/hostrun" "%s.wasm" "$@"\n' "$f" "$HERE" "$f" > "$f"; chmod +x "$f" ;; esac
  done
  in_wasm "$dir" "HOSTRUN_ROOT='$dir' SHIM='$SHIM' make -k -j$JOBS check > test.log 2>&1"; summary "$dir/test.log"
}
steps "$@"
