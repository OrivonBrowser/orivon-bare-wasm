#!/bin/bash
# FFmpeg 7.1 and part of its own tests (fate). ffmpeg.sh linux|wasm|test-linux|test-host [fate targets]
. "$(dirname "$0")/common.sh"
V=7.1.1 URL=https://ffmpeg.org/releases/ffmpeg-7.1.1.tar.xz SUM=733984395e0dbbe5c046abda2dc49a5544e7e0e1e2366bba849222ae9e3a03b1
OPTS="--disable-asm --disable-doc --disable-autodetect --disable-network"
# Tests that need no samples from the network.
FATE="fate-checkasm fate-libavutil fate-filter-video fate-acodec fate-lavf-audio"

linux () { tree ffmpeg-$V $URL $SUM "$OUT/ffmpeg-linux"; sandbox "$OUT/ffmpeg-linux" sh -c "./configure $OPTS > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/ffmpeg-linux/make.log"; }
wasm () {
  wasm_env_file; tree ffmpeg-$V $URL $SUM "$OUT/ffmpeg-wasm"
  in_wasm "$OUT/ffmpeg-wasm" "./configure $OPTS --enable-cross-compile --arch=wasm32 --target-os=linux --cc=wasixcc --cxx=wasix++ --ar=llvm-ar --ranlib=llvm-ranlib --nm=llvm-nm --host-cc=cc --target-exec='$HERE/hostrun' --target-path='$OUT/ffmpeg-wasm' --prefix=/usr/local > configure.log 2>&1 && $MAKE_WASM ffmpeg ffprobe > make.log 2>&1" ||
    first_errors "$OUT/ffmpeg-wasm/make.log" "$OUT/ffmpeg-wasm/ffbuild/config.log"
}
fate () { grep -c '^TEST' "$1" | sed 's/^/run: /'; grep -E '^make.*\*\*\*' "$1" | sed 's/.*tests\/Makefile:[0-9]*: /failed: /' | head -30; }
test_linux () { sandbox "$OUT/ffmpeg-linux" sh -c "make -k -j$JOBS ${*:-$FATE} > test.log 2>&1"; fate "$OUT/ffmpeg-linux/test.log"; }
test_host () {
  local dir=$OUT/ffmpeg-wasm; host_env "$dir"; wasm_env_file
  in_wasm "$dir" "HOSTRUN_ROOT='$dir' SHIM='$SHIM' $MAKE_WASM -k ${*:-$FATE} > test.log 2>&1"; fate "$dir/test.log"
}
steps "$@"
