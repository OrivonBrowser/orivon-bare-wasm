#!/bin/bash
# FFmpeg 7.1.1, its tests (FATE) that need no sample files, and ffmpeg-convert.sh (convert-linux, convert-host), which makes, converts and reads real files.
NAME=ffmpeg URL=https://codeload.github.com/FFmpeg/FFmpeg/tar.gz/refs/tags/n7.1.1
SUM=f117507dc501f2a6c11f9241d8d0c3213846cfad91764361af37befd6b6c523d
. "$(dirname "$0")/common.sh"
OPTS="--disable-doc --disable-autodetect"
linux () { tree "$L" && cd "$L" && ./configure $OPTS && make -j "$JOBS" all; }
host () {
  tree "$W/src" && wasm_env && cd "$W/src" &&
  ./configure $OPTS --enable-cross-compile --arch=wasm32 --target-os=linux --cc=wasixcc --cxx=wasix++ --ar=llvm-ar --ranlib=llvm-ranlib --nm=llvm-nm \
    --host-cc=cc --disable-stripping --target-exec="$HERE/hostrun" --target-path="$W/src" &&
  WASIXCC_RUN_WASM_OPT=yes make -j "$JOBS" all
}
test_linux () { cd "$L" && make -k -j "$JOBS" fate; }
test_host () { wasm_env && cd "$W/src" && WASIXCC_RUN_WASM_OPT=yes make -k -j "$JOBS" ${FATE:-fate}; }
convert_linux () { bash "$HERE/ffmpeg-convert.sh" "" "$L" "$CACHE/$NAME/convert-linux"; }
convert_host () { wasm_env && bash "$HERE/ffmpeg-convert.sh" "$HERE/hostrun" "$W/src" "$W/convert"; }
recipe "$@"
