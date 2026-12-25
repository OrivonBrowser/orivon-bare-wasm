#!/bin/bash
# build.sh <out>: builds the programs the app tab spec of real programs runs (Orivon's test of them, opt-in by
# WASIX_PROGRAMS=<out>) with their pinned releases and no patch, and lays them in <out>/bin by the names a shell knows.
# Needs scripts/env.sh sourced, libc/dev.sh eh fork run, and SHIM naming a checkout of orivon-shim.
set -eu
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)
P=$ROOT/libc/orivon/programs
OUT=$(mkdir -p "$1/bin" && cd "$1" && pwd)
PROG=${PROG_OUT:-$ROOT/build/programs}
export JOBS=${JOBS:-2}

# A program already built is kept: a second run adds only what is missing.
built () { [ -f "$PROG/$1" ]; }
built ncurses-wasm/install/lib/libncursesw.a || bash "$P/term-git/ncurses.sh" wasm
built bash-wasm/bash || bash "$P/term/bash.sh" wasm
built less-wasm/less || bash "$P/term-git/less.sh" wasm
built git-wasm/git || bash "$P/term-git/git.sh" wasm
built vim-wasm/src/vim || bash "$P/term-git/vim.sh" wasm
built coreutils-wasm/src/sleep || bash "$P/term/coreutils.sh" wasm
built libevent-wasm/install/lib/libevent.a || bash "$P/term-git/libevent.sh" wasm
cp "$PROG/bash-wasm/bash" "$PROG/less-wasm/less" "$PROG/git-wasm/git" "$PROG/vim-wasm/src/vim" "$OUT/bin/"
for t in ls sort wc cat head tr seq sleep; do cp "$PROG/coreutils-wasm/src/$t" "$OUT/bin/"; done

# The rest the recipes of serve/ and lang/ build together with their test programs; here only the program is wanted.
export PATH="$BW_TOOLS/llvm/bin:$PATH" CC=wasixcc AR=llvm-ar RANLIB=llvm-ranlib NM=llvm-nm STRIP=true
export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no
WORK=$(mktemp -d "$PROG/tab.XXXXXX")
unpack () { mkdir -p "$WORK/$1" && tar xf "$2" -C "$WORK/$1" --strip-components=1 "${@:3}" && cd "$WORK/$1"; }
get () { # get <file> <url> <sha256>
  mkdir -p "$PROG/dl"
  [ -f "$PROG/dl/$1" ] || curl -fsSL -o "$PROG/dl/$1" "$2"
  echo "$3  $PROG/dl/$1" | sha256sum -c --status
}

# zlib for curl, and libevent's sample server.
e=$PROG/libevent-wasm/install
WASIXCC_RUN_WASM_OPT=yes wasixcc -O1 -w "$PROG/src/libevent-2.1.12-stable/sample/http-server.c" -I"$e/include" -I"$PROG/libevent-wasm" "$e/lib/libevent.a" -o "$OUT/bin/http-server"
get zlib-1.3.1.tgz https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.3.1 17e88863f3600672ab49182f217281b6fc4d3c762bde361935e436a95214d05c
unpack zlib "$PROG/dl/zlib-1.3.1.tgz"
CHOST=wasm32 ./configure --static --prefix="$PROG/deps" > configure.log 2>&1
WASIXCC_RUN_WASM_OPT=yes make -j "$JOBS" libz.a > make.log 2>&1
make install > install.log 2>&1

get sqlite.tgz https://codeload.github.com/sqlite/sqlite/tar.gz/refs/tags/version-3.50.4 74ed9d2e5930d79564d92b838a61f943a9df01403b51f479fb64ce9aa5dca70d
unpack sqlite "$PROG/dl/sqlite.tgz"
./configure --disable-tcl > configure.log 2>&1
CC=cc make -j "$JOBS" sqlite3.c shell.c > amalgamation.log 2>&1
WASIXCC_RUN_WASM_OPT=yes wasixcc -O1 -w -D_GNU_SOURCE -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION shell.c sqlite3.c -o "$OUT/bin/sqlite3"

get openssl.tgz https://github.com/openssl/openssl/releases/download/openssl-3.5.2/openssl-3.5.2.tar.gz c53a47e5e441c930c3928cf7bf6fb00e5d129b630e0aa873b08258656e7345ec
unpack openssl "$PROG/dl/openssl.tgz" --exclude='*/fuzz/corpora' --exclude='*.pod'
# no-pic and no-engine: -fPIC is refused beside fork, and the engines want kernel headers.
WASIXCC_RUN_WASM_OPT=yes ./Configure linux-generic32 no-shared no-pic no-docs no-asm no-tests no-apps no-engine no-ktls --prefix="$PROG/deps" --libdir=lib > configure.log 2>&1
WASIXCC_RUN_WASM_OPT=yes make -j "$JOBS" build_libs > make.log 2>&1
make install_dev > install.log 2>&1

get curl.tgz https://github.com/curl/curl/releases/download/curl-8_15_0/curl-8.15.0.tar.gz d85cfc79dc505ff800cb1d321a320183035011fa08cb301356425d86be8fc53c
unpack curl "$PROG/dl/curl.tgz"
PKG_CONFIG_LIBDIR=$PROG/deps/lib/pkgconfig CONFIG_SITE=$P/serve/config.site WASIXCC_RUN_WASM_OPT=no ./configure --host=wasm32-wasi \
  --disable-shared --without-libpsl --without-brotli --without-zstd --without-nghttp2 --without-libidn2 --disable-ldap --disable-docs \
  --with-openssl="$PROG/deps" --with-zlib="$PROG/deps" > configure.log 2>&1
WASIXCC_RUN_WASM_OPT=yes make -j "$JOBS" > make.log 2>&1
cp src/curl "$OUT/bin/"

get lua.tgz http://archive.ubuntu.com/ubuntu/pool/main/l/lua5.4/lua5.4_5.4.8.orig.tar.gz 4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae
unpack lua "$PROG/dl/lua.tgz"
WASIXCC_RUN_WASM_OPT=yes make -C src -j "$JOBS" posix CC=wasixcc 'AR=llvm-ar rcu' RANLIB=llvm-ranlib > make.log 2>&1
cp src/lua "$OUT/bin/"
echo "programs in $OUT/bin: $(ls "$OUT/bin" | tr '\n' ' ')"
