#!/bin/bash
# libraries.sh: builds, as static libraries for WASIX, what the add-ons of this pack take from a package manager on other systems. scripts/build.sh
# runs it before CMake with BW_ROOT, BW_SRC and BW_BUILD. Everything goes to <build>/media (include/, lib/), where patches/<add-on>/ looks.
# A library is built again only when its pin, its patches or this file change.
set -euo pipefail
PACK=$(cd "$(dirname "$0")" && pwd); ROOT=${BW_ROOT:-$(cd "$PACK/../.." && pwd)}
SRC=${BW_SRC:?}; OUT=${BW_BUILD:?}; P=$OUT/media; W=$OUT/media-build; JOBS=${BW_JOBS:-2}
mkdir -p "$P/include" "$P/lib" "$W" "$PACK/dist"

stamp() { # <name>...: what a library was built from
  local n; { cat "$PACK/libraries.sh" "$ROOT/bare/cmake/wasix.cmake"; for n in "$@"; do cat "$SRC/$n/.git/pinned"; cat "$PACK/patches/$n"/*.patch 2>/dev/null || true; done; } | sha256sum | cut -c1-64
}
fresh() { [ "$(cat "$W/$1.stamp" 2>/dev/null)" = "$2" ]; }
cmake_library() { # <name> <cmake argument>...
  local name=$1; shift; local s; s=$(stamp "$name"); fresh "$name" "$s" && return 0
  rm -rf "${W:?}/$name"
  cmake -S "$SRC/$name" -B "$W/$name" -G Ninja -Wno-dev -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$ROOT/bare/cmake/wasix.cmake" \
    -DCMAKE_INSTALL_PREFIX="$P" -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_SHARED_LIBS=OFF "$@" > "$W/$name.log" 2>&1 &&
    cmake --build "$W/$name" -j "$JOBS" >> "$W/$name.log" 2>&1 && cmake --install "$W/$name" >> "$W/$name.log" 2>&1 ||
    { tail -40 "$W/$name.log" >&2; echo "libraries.sh: $name does not build" >&2; return 1; }
  echo "$s" > "$W/$name.stamp"
}

# libjpeg-turbo refuses to be a folder of another CMake project. It has no SIMD code for WebAssembly: the plain C path.
cmake_library libjpeg-turbo -DENABLE_SHARED=OFF -DWITH_SIMD=OFF -DWITH_TOOLS=OFF -DWITH_TESTS=OFF -DWITH_TURBOJPEG=OFF

# The libraries under the LGPL are fetched here, not by scripts/fetch.mjs: packaging/notices.mjs takes no part under it, so this script writes
# their notices, with the exact source of each.
NOTICES=$PACK/dist/libraries-notices.txt
pin() { node -p "require('$PACK/deps.json').lgpl['$1'].$2"; }
lgpl_source() { # <name>: the pinned archive in $W/<name>-source, with patches given after it applied
  local name=$1 to=$W/$1-source s; shift
  s=$( { pin "$name" sha256; cat "$@" /dev/null; } | sha256sum | cut -c1-64)
  [ "$(cat "$to/.ready" 2>/dev/null)" = "$s" ] && return 0
  rm -rf "$to"; mkdir -p "$to"
  curl -sSfL --retry 4 -m 600 -o "$W/$name.archive" "$(pin "$name" url)"
  echo "$(pin "$name" sha256)  $W/$name.archive" | sha256sum -c --quiet
  tar xf "$W/$name.archive" -C "$to" --strip-components=1; rm "$W/$name.archive"
  local patch; for patch in "$@"; do patch -p1 -s -d "$to" < "$patch"; done
  echo "$s" > "$to/.ready"
}
lgpl_notice() { # <name> <licence file> <how it was changed>
  printf '### %s %s\n\nLicence: GNU Lesser General Public License\nExact source: %s\nSHA-256: %s\nChanges: %s\nBuild script: packs/media/libraries.sh of https://github.com/OrivonBrowser/orivon-bare-wasm\n\n' \
    "$1" "$(pin "$1" version)" "$(pin "$1" url)" "$(pin "$1" sha256)" "$3"
  cat "$W/$1-source/$2"; echo
}
HOST_FLAGS="-D__wasix__=1 -D__wasi__=1 -U__linux__ -U__linux -Ulinux -O2 -DNDEBUG"
autotools_library() { # <name> <configure argument>...: a library of lgpl_source
  local name=$1; shift; local s; s=$( { cat "$PACK/libraries.sh" "$W/$name-source/.ready"; } | sha256sum | cut -c1-64); fresh "$name" "$s" && return 0
  rm -rf "${W:?}/$name"; mkdir -p "$W/$name"
  ( cd "$W/$name" && "$W/$name-source/configure" --host=wasm32-wasi --prefix="$P" --libdir="$P/lib" --enable-static --disable-shared --with-pic \
      CC=wasixcc CXX=wasix++ AR=wasixar RANLIB=wasixranlib CFLAGS="$HOST_FLAGS" CXXFLAGS="$HOST_FLAGS" "$@" && make -j "$JOBS" && make install ) > "$W/$name.log" 2>&1 ||
    { tail -40 "$W/$name.log" >&2; echo "libraries.sh: $name does not build" >&2; return 1; }
  echo "$s" > "$W/$name.stamp"
}

# libexif, with the patch bare-exif gives its own build.
lgpl_source libexif "$SRC"/bare-exif/cmake/ports/libexif/patches/*.patch
autotools_library libexif --disable-docs --disable-nls

# The codecs under FFmpeg and libheif. None has processor assembly here: each takes its plain C path.
export PKG_CONFIG_LIBDIR=$P/lib/pkgconfig
cmake_library opus -DOPUS_DISABLE_INTRINSICS=ON -DOPUS_BUILD_TESTING=OFF -DOPUS_BUILD_PROGRAMS=OFF
cmake_library svt-av1 -DCOMPILE_C_ONLY=ON -DBUILD_APPS=OFF -DBUILD_TESTING=OFF -DSVT_AV1_LTO=OFF

s=$(stamp dav1d)
if ! fresh dav1d "$s"; then
  rm -rf "${W:?}/dav1d"
  cat > "$W/dav1d.cross" <<TXT
[binaries]
c = 'wasixcc'
ar = 'wasixar'
ranlib = 'wasixranlib'
[built-in options]
c_args = ['-D__wasix__=1', '-D__wasi__=1', '-U__linux__', '-U__linux', '-Ulinux']
[host_machine]
system = 'wasi'
cpu_family = 'wasm32'
cpu = 'wasm32'
endian = 'little'
TXT
  { meson setup "$W/dav1d" "$SRC/dav1d" --cross-file "$W/dav1d.cross" --prefix="$P" --libdir=lib --buildtype=release -Ddefault_library=static \
      -Denable_asm=false -Denable_tests=false -Denable_tools=false && ninja -C "$W/dav1d" -j "$JOBS" install; } > "$W/dav1d.log" 2>&1 ||
    { tail -40 "$W/dav1d.log" >&2; echo "libraries.sh: dav1d does not build" >&2; exit 1; }
  echo "$s" > "$W/dav1d.stamp"
fi

s=$(stamp libvpx)
if ! fresh libvpx "$s"; then
  rm -rf "${W:?}/libvpx"; mkdir -p "$W/libvpx"
  ( cd "$W/libvpx" && CC=wasixcc CXX=wasix++ LD=wasixcc AR=wasixar NM="$BW_TOOLS/llvm/bin/llvm-nm" STRIP=true CFLAGS="$HOST_FLAGS" CXXFLAGS="$HOST_FLAGS" \
      "$SRC/libvpx/configure" --target=generic-gnu --prefix="$P" --libdir="$P/lib" --enable-static --disable-shared --enable-pic --enable-vp8 --enable-vp9 \
      --disable-examples --disable-docs --disable-tools --disable-unit-tests && make -j "$JOBS" && make install ) > "$W/libvpx.log" 2>&1 ||
    { tail -40 "$W/libvpx.log" >&2; echo "libraries.sh: libvpx does not build" >&2; exit 1; }
  echo "$s" > "$W/libvpx.stamp"
fi

# libde265 and libheif, with the patches bare-heif gives its own build, and its choice of what libheif holds.
cmake_lgpl() { # <name> <cmake argument>...
  local name=$1; shift; local s; s=$( { cat "$PACK/libraries.sh" "$W/$name-source/.ready"; } | sha256sum | cut -c1-64); fresh "$name" "$s" && return 0
  rm -rf "${W:?}/$name"
  cmake -S "$W/$name-source" -B "$W/$name" -G Ninja -Wno-dev -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$ROOT/bare/cmake/wasix.cmake" \
    -DCMAKE_INSTALL_PREFIX="$P" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_FIND_ROOT_PATH="$P" -DBUILD_SHARED_LIBS=OFF "$@" > "$W/$name.log" 2>&1 &&
    cmake --build "$W/$name" -j "$JOBS" >> "$W/$name.log" 2>&1 && cmake --install "$W/$name" >> "$W/$name.log" 2>&1 ||
    { tail -40 "$W/$name.log" >&2; echo "libraries.sh: $name does not build" >&2; return 1; }
  echo "$s" > "$W/$name.stamp"
}
ports=$SRC/bare-heif/cmake/ports
lgpl_source libde265 "$ports"/libde265/patches/*.patch
cmake_lgpl libde265 -DENABLE_SDL=OFF -DENABLE_DECODER=OFF -DENABLE_ENCODER=OFF
lgpl_source libheif "$ports"/libheif/patches/*.patch
cmake_lgpl libheif -DBUILD_TESTING=OFF -DBUILD_DOCUMENTATION=OFF -DENABLE_PLUGIN_LOADING=OFF -DWITH_EXAMPLES=OFF -DWITH_LIBSHARPYUV=OFF \
  -DWITH_GDK_PIXBUF=OFF -DWITH_X265=OFF -DWITH_X264=OFF -DWITH_OpenH264_ENCODER=OFF -DWITH_OpenH264_DECODER=OFF -DWITH_AOM_ENCODER=OFF -DWITH_AOM_DECODER=OFF \
  -DWITH_SvtEnc=OFF -DWITH_RAV1E=OFF -DWITH_JPEG_DECODER=OFF -DWITH_JPEG_ENCODER=OFF -DCMAKE_DISABLE_FIND_PACKAGE_TIFF=ON -DCMAKE_DISABLE_FIND_PACKAGE_JPEG=ON \
  -DCMAKE_DISABLE_FIND_PACKAGE_PNG=ON -DCMAKE_DISABLE_FIND_PACKAGE_WEBP=ON -DENABLE_MULTITHREADING_SUPPORT=OFF \
  -DWITH_DAV1D=ON -DDAV1D_INCLUDE_DIR="$P/include" -DDAV1D_LIBRARY="$P/lib/libdav1d.a" -DWITH_LIBDE265=ON -DLIBDE265_INCLUDE_DIR="$P/include" -DLIBDE265_LIBRARY="$P/lib/libde265.a"

# The ISO file part of GPAC, as bare-gpac configures it, with the two patches its port has for a library alone.
gpac_ports=$SRC/bare-gpac/cmake/ports/libgpac/patches
lgpl_source gpac "$gpac_ports"/01-*.patch "$gpac_ports"/02-*.patch "$PACK"/patches/gpac/*.patch
s=$( { cat "$PACK/libraries.sh" "$W/gpac-source/.ready"; } | sha256sum | cut -c1-64)
if ! fresh gpac "$s"; then
  rm -rf "${W:?}/gpac"; mkdir -p "$W/gpac"
  flags="$HOST_FLAGS -Uunix -DGPAC_STATIC_LIB -DGF_EXPORT= -ffunction-sections -fdata-sections"
  none=()
  for one in zlib opensvc openhevc platinum freetype ssl jpeg openjpeg png mad a52 xvid faad ffmpeg freenect vorbis theora nghttp2 ngtcp2 nghttp3 \
    oss dvb4linux alsa pulseaudio jack directfb hid lzma tinygl vtb ogg sdl caption mpeghdec libcaca curl; do none+=("--use-$one=no"); done
  ( cd "$W/gpac" && AR=wasixar RANLIB=wasixranlib CFLAGS="$flags" "$W/gpac-source/configure" --prefix="$P" --static-build --enable-pic --isomedia-only --disable-all \
      --enable-isoff --enable-isoff-write --enable-isoff-frag --enable-parsers --disable-rmtws --disable-directfb --disable-hid --disable-lzma --disable-vtb \
      "${none[@]}" --target-os=Linux --cpu=wasm32 --cc=wasixcc --extra-cflags="$flags" && make -j "$JOBS" lib && make install-lib ) > "$W/gpac.log" 2>&1 ||
    { tail -40 "$W/gpac.log" >&2; echo "libraries.sh: gpac does not build" >&2; exit 1; }
  echo "$s" > "$W/gpac.stamp"
fi

# FFmpeg as bare-ffmpeg builds it, without --enable-gpl and with nothing of the computer's. The filters it leaves out have memory faults in this release.
lgpl_source ffmpeg
FILTERS=adrawgraph,aecho,amovie,dctdnoiz,drawgraph,flanger,headphone,histogram,mcompand,movie,removegrain,removelogo,showfreqs,showvolume,swapuv,thistogram,tremolo,v360,vibrato,waveform
s=$( { cat "$PACK/libraries.sh" "$W/ffmpeg-source/.ready" "$W"/{dav1d,opus,svt-av1,libvpx}.stamp; } | sha256sum | cut -c1-64)
if ! fresh ffmpeg "$s"; then
  rm -rf "${W:?}/ffmpeg"; mkdir -p "$W/ffmpeg"
  ( cd "$W/ffmpeg" && "$W/ffmpeg-source/configure" --prefix="$P" --libdir="$P/lib" --enable-cross-compile --target-os=none --arch=wasm32 \
      --cc=wasixcc --cxx=wasix++ --ld=wasixcc --ar=wasixar --ranlib=wasixranlib --nm="$BW_TOOLS/llvm/bin/llvm-nm" --strip=true --host-cc=cc --host-ld=cc \
      --pkg-config=pkg-config --pkg-config-flags=--static --extra-cflags="-D__wasix__=1 -D__wasi__=1 -U__linux__ -U__linux -Ulinux -I$P/include" \
      --extra-ldflags="-L$P/lib" --disable-autodetect --disable-doc --disable-programs --disable-network --disable-debug --disable-asm --enable-pic \
      --enable-pthreads --enable-libdav1d --enable-libsvtav1 --enable-libopus --enable-libvpx --disable-filter="$FILTERS" && make -j "$JOBS" && make install ) > "$W/ffmpeg.log" 2>&1 ||
    { tail -40 "$W/ffmpeg.log" >&2; tail -60 "$W/ffmpeg/ffbuild/config.log" >&2; echo "libraries.sh: ffmpeg does not build" >&2; exit 1; }
  echo "$s" > "$W/ffmpeg.stamp"
fi

# resvg, the SVG library bare-svg wraps, in Rust: the toolchain is the one packs/peartube pins. Panics unwind, as in a native build, so that the two
# functions bare-svg's patch guards answer an error.
export RUST_WASIX=${RUST_WASIX:-$BW_TOOLS/rust-wasix}
bash "$ROOT/packs/peartube/toolchain.sh"
RT=wasm32-wasmer-wasi-dl
rust_env=(RUSTC="$RUST_WASIX/bin/rustc" RUSTC_BOOTSTRAP=1 CXXSTDLIB_wasm32_wasmer_wasi_dl= CC_wasm32_wasmer_wasi_dl=wasixcc AR_wasm32_wasmer_wasi_dl=llvm-ar
  CARGO_TARGET_WASM32_WASMER_WASI_DL_RUSTFLAGS="-Z tls-model=local-exec -C panic=unwind -C llvm-args=-wasm-use-legacy-eh=false --remap-path-prefix=$SRC=/build --remap-path-prefix=${CARGO_HOME:-$HOME/.cargo}=/cargo --remap-path-prefix=$RUST_WASIX=/rust")
s=$(stamp resvg)
if ! fresh resvg "$s"; then
  env "${rust_env[@]}" CARGO_TARGET_DIR="$W/resvg" CARGO_BUILD_JOBS="$JOBS" cargo build --locked --release --target $RT -Z build-std=std,panic_unwind \
    --manifest-path "$SRC/resvg/crates/c-api/Cargo.toml" > "$W/resvg.log" 2>&1 || { tail -40 "$W/resvg.log" >&2; echo "libraries.sh: resvg does not build" >&2; exit 1; }
  cp "$W/resvg/$RT/release/libresvg.a" "$P/lib/"; cp "$SRC/resvg/crates/c-api/resvg.h" "$P/include/"
  env "${rust_env[@]}" cargo metadata --format-version 1 --filter-platform $RT --manifest-path "$SRC/resvg/crates/c-api/Cargo.toml" > "$W/metadata-resvg.json"
  env "${rust_env[@]}" cargo metadata --format-version 1 --filter-platform $RT --manifest-path "$RUST_WASIX/lib/rustlib/src/rust/library/Cargo.toml" > "$W/metadata-std.json"
  echo "$s" > "$W/resvg.stamp"
fi

# A program without bare-ffmpeg (addons.pictures.json) holds no FFmpeg, and its notices name none.
write_notices() { # <file> <with ffmpeg: yes or no>
{
  printf 'The libraries that libraries.sh builds from deps.json are listed above as parts of their own. These are under the LGPL: anybody can build the\n'
  printf 'program again from its repository with another copy of each.\n\n'
  lgpl_notice libexif COPYING "patches/01-intptr.patch of bare-exif's cmake/ports/libexif"
  lgpl_notice libde265 COPYING "the patches of bare-heif's cmake/ports/libde265"
  lgpl_notice libheif COPYING "the patches of bare-heif's cmake/ports/libheif"
  [ "$2" = no ] || lgpl_notice ffmpeg COPYING.LGPLv2.1 "none. Configured without --enable-gpl and --enable-nonfree"
  lgpl_notice gpac COPYING "the patches 01 and 02 of bare-gpac's cmake/ports/libgpac, and packs/media/patches/gpac"
  printf '### The Rust crates in libresvg.a\n\n'
  node "$ROOT/packs/peartube/notices.mjs" "$W"/metadata-{resvg,std}.json -- "$P/lib/libresvg.a"
} > "$1.new"
  mv "$1.new" "$1"
}
write_notices "$NOTICES" yes
write_notices "${NOTICES%.txt}.pictures.txt" no
