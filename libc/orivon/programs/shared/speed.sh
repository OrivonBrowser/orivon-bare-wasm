#!/bin/bash
# What the check of every memory access costs a program that shares memory: sqlite's speedtest1 and zstd, run by
# speed.mjs as built, rewritten with every check, and rewritten as the host does it.
#   bash libc/orivon/programs/shared/speed.sh [rounds]
NAME=speed
SHARED=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# shellcheck source=../serve/lib.sh
. "$SHARED/../serve/lib.sh"
SQLITE=https://codeload.github.com/sqlite/sqlite/tar.gz/refs/tags/version-3.47.2
ZSTD=https://codeload.github.com/facebook/zstd/tar.gz/refs/tags/v1.5.6
B=$CACHE/speed

get () { # get <folder> <url>
  [ -d "$B/$1" ] && return 0
  mkdir -p "$B/$1" && curl -fsSL "$2" | tar xz -C "$B/$1" --strip-components=1
}
get sqlite "$SQLITE" && get zstd "$ZSTD" || exit 1
[ -f "$B/sqlite/sqlite3.c" ] || (cd "$B/sqlite" && ./configure > ../sqlite.log 2>&1 && make sqlite3.c >> ../sqlite.log 2>&1) || exit 1
KIND=eh; wasm_env
Z=$B/zstd/lib
wasixcc -O2 -DZSTD_DISABLE_ASM -I"$Z" "$SHARED/zbench.c" "$Z"/common/*.c "$Z"/compress/*.c "$Z"/decompress/*.c -o "$B/zstd.wasm" || exit 1
wasixcc -O2 -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_TEMP_STORE=3 -I"$B/sqlite" "$B/sqlite/test/speedtest1.c" "$B/sqlite/sqlite3.c" -o "$B/sqlite.wasm" || exit 1
for where in node chromium; do node "$SHARED/speed.mjs" "$B" "$where" "${1:-3}"; done
