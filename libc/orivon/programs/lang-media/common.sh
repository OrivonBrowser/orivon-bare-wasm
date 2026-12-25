# What the recipes of this folder share. A recipe names a pinned release and says how it is built and tested; it patches
# nothing.
#
#   bash libc/orivon/programs/lang-media/<name>.sh [fetch] [linux] [host] [test-linux] [test-host]
#
# Every step but fetch runs the program's own build scripts and code, so it runs in the sandbox of libc/test.sh. PROGRAMS_CACHE
# holds sources and builds (build/programs-media); nothing there is committed. KIND (eh, fork, pic) names the build of our library.
set -u
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd); ROOT=$(cd "$HERE/../../../.." && pwd)
CACHE=${PROGRAMS_CACHE:-$ROOT/build/programs-media}; JOBS=${JOBS:-2}; SHORT=${MEDIA_SHORT:-/tmp/media}
: "${SHIM:?SHIM names a checkout of orivon-shim}"
# The host's side of a program: GUEST is the folder it sees as /, W the folder it is built in, which has the same name in
# both (a link leads there from outside), so a path compiled into a test still leads to its file.
GUEST=$CACHE/$NAME/guest; W=$SHORT/$NAME; DEPS=$CACHE/deps; L=$CACHE/$NAME/linux

fetch () {
  mkdir -p "$CACHE/dl" "$CACHE/$NAME"
  [ -f "$CACHE/dl/$NAME.tgz" ] || curl -fsSL -o "$CACHE/dl/$NAME.tgz" "$URL" || return 1
  echo "$SUM  $CACHE/dl/$NAME.tgz" | sha256sum -c --status || { echo "$NAME: the archive is not the pinned one"; return 1; }
}
# GoogleTest's sources, for a recipe whose tests are written with it: under $CACHE/gtest/src. Run by a fetch step.
gtest_fetch () {
  [ -f "$CACHE/gtest/src/CMakeLists.txt" ] && return 0
  mkdir -p "$CACHE/dl" "$CACHE/gtest/src"
  curl -fsSL -o "$CACHE/dl/gtest.tgz" https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.15.2 &&
    echo "7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926  $CACHE/dl/gtest.tgz" | sha256sum -c --status &&
    tar xf "$CACHE/dl/gtest.tgz" --strip-components=1 -C "$CACHE/gtest/src"
}
# zlib for a program that reads deflate: fetched by zlib_fetch in a fetch step, built into $DEPS by zlib_dep in a host step.
zlib_fetch () {
  mkdir -p "$CACHE/dl"
  [ -f "$CACHE/dl/zlib.tgz" ] || curl -fsSL -o "$CACHE/dl/zlib.tgz" https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.3.1 || return 1
  echo "17e88863f3600672ab49182f217281b6fc4d3c762bde361935e436a95214d05c  $CACHE/dl/zlib.tgz" | sha256sum -c --status
}
zlib_dep () {
  [ -f "$DEPS/lib/libz.a" ] && return 0
  mkdir -p "$W/zlib" && tar xf "$CACHE/dl/zlib.tgz" --strip-components=1 -C "$W/zlib" &&
  (cd "$W/zlib" && CHOST=wasm32 ./configure --static --prefix="$DEPS" && make -j "$JOBS" libz.a && make install)
}
# tree <folder>: a fresh source tree, unpacked once.
tree () {
  [ -f "$1/.unpacked" ] && return 0
  rm -rf "$1"; mkdir -p "$1" && tar xf "$CACHE/dl/$NAME.tgz" --strip-components=1 -C "$1" && touch "$1/.unpacked"
}
wasm_env () {
  export CC=wasixcc CXX=wasix++ AR=llvm-ar RANLIB=llvm-ranlib NM=llvm-nm STRIP=true
  export PATH="$BW_TOOLS/llvm/bin:$PATH" PKG_CONFIG_LIBDIR=$DEPS/lib/pkgconfig
  export SHIM HOSTRUN_ROOT=$GUEST HOSTRUN_TMP=$CACHE/$NAME/hosttmp TMPDIR=$W/tmp
  case ${KIND:-eh} in
    fork) export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes ;;
    pic) export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes WASIXCC_RUN_WASM_OPT=no ;;
    *) export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=no ;;
  esac
  mkdir -p "$TMPDIR"
}
# A CMake build for a Linux program of another processor: its tests run through hostrun.
wasm_cmake () { cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HERE/../serve/wasix.cmake" -DCMAKE_CROSSCOMPILING_EMULATOR="$HERE/hostrun" -DCMAKE_PREFIX_PATH="$DEPS" -DCMAKE_FIND_ROOT_PATH="$DEPS" -DCMAKE_BUILD_TYPE=Release -DCMAKE_SKIP_RPATH=ON \
  -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY "$@"; }

# wrap <folder>...: for a test that starts a program itself and not through an emulator: each program built into one of the
# folders is moved aside to <name>.wasm and a script that runs it put in its place.
wrap () {
  local f
  for f in $(find "$@" -maxdepth 1 -type f -executable 2> /dev/null); do
    case $f in *.wasm | *.so | *.so.*) continue ;; esac
    case $(head -c4 "$f" | od -An -tx1) in ' 00 61 73 6d') mv "$f" "$f.wasm"; printf '#!/bin/sh\nexec "%s/hostrun" "$0" "$@"\n' "$HERE" > "$f"; chmod +x "$f" ;; esac
  done
}

recipe () {
  [ $# = 0 ] && set -- fetch linux host test-linux test-host
  local step status=0
  for step in "$@"; do
    case $step in
      fetch) fetch || return 1 ;;
      *) mkdir -p "$CACHE/$NAME/log" "$CACHE/$NAME/home" "$DEPS"
         if [ -n "${IN_SANDBOX:-}" ]; then "${step/-/_}"; else
           mkdir -p "$SHORT" "$GUEST$W"; [ -e "$W" ] || ln -s "$GUEST$W" "$W"
           [ "$(id -u)" != 0 ] || chown -R orv "$CACHE/$NAME" "$DEPS" "$SHORT"
           IN_SANDBOX=yes HOME=$CACHE/$NAME/home bash "$ROOT/libc/test.sh" --sandbox bash "$0" "$step" > "$CACHE/$NAME/log/$step.log" 2>&1
           status=$?; echo "$NAME $step: $([ $status = 0 ] && echo ok || echo "FAILED $status")"
           [ $status = 0 ] || { case $step in test*) ;; *) return 1 ;; esac; }
         fi ;;
    esac
  done
}
