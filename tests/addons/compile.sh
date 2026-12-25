#!/bin/bash
# compile.sh: every C and C++ file of each add-on of this folder and of the library under it, compiled for WASIX against the headers of
# Bare, libjs, libuv and libutf. Objects go to $OUT/<add-on>/. BARE_HEADERS names the include folder of the npm package bare-headers.
# UV_INCLUDE names libuv's include folder (default: the pinned one).
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); . "$ROOT/tests/addons/flags.sh"; . "$ROOT/scripts/env.sh"
OUT=${OUT:-$ROOT/build/addons}; : "${BARE_HEADERS:?BARE_HEADERS names bare-headers/include}"; UV_INCLUDE=${UV_INCLUDE:-$S/libuv/include}
[ -f "$S/libsodium/src/libsodium/include/sodium/version.h" ] || cp "$S/libsodium/builds/msvc/version.h" "$S/libsodium/src/libsodium/include/sodium/version.h"
CC="wasixcc -O2 -std=gnu11 -ffunction-sections"; CXX="wasix++ -O2 -std=c++20 -ffunction-sections"
JS="-I$S/libjs/include -I$BARE_HEADERS -I$UV_INCLUDE -I$S/libutf/include"
list=$(mktemp); trap 'rm -f "$list"' EXIT
add () { local group=$1 src=$2 cc=$3; shift 3; printf '%s\n' "mkdir -p $OUT/$group && $cc $* -c $src -o $OUT/$group/$(basename "${src%.*}").o 2> $OUT/$group/$(basename "${src%.*}").log || { echo FAIL $src; head -20 $OUT/$group/$(basename "${src%.*}").log; }" >> "$list"; }
SI="-I$S/libsodium/src/libsodium/include"
for f in $(sodium_sources); do add sodium "$f" "$CC" $SODIUM_DEFS $SODIUM_CFLAGS $SI -I$S/libsodium/src/libsodium/include/sodium; done
for f in $S/sodium-native/extensions/*/*.c; do add sodium-native "$f" "$CC" -DSODIUM_STATIC=1 $SI; done
add sodium-native $S/sodium-native/binding.cc "$CXX" $JS -I$S/libjstl-sodium-simdle/include $SI -DSODIUM_STATIC=1
for f in $UDX_SOURCES; do add libudx $S/libudx/src/$f.c "$CC" $JS -I$S/libudx/include; done
add udx-native $S/udx-native/binding.cc "$CXX" $JS -I$S/libjstl-udx-quickbit/include -I$S/libudx/include
add libsimdle $S/libsimdle/src/extern.c "$CC" -I$S/libsimdle/include
add libquickbit $S/libquickbit/src/quickbit.c "$CC" -I$S/libquickbit/include -I$S/libsimdle/include
add quickbit-native $S/quickbit-native/binding.cc "$CXX" $JS -I$S/libjstl-udx-quickbit/include -I$S/libquickbit/include -I$S/libsimdle/include
add simdle-native $S/simdle-native/binding.cc "$CXX" $JS -I$S/libjstl-sodium-simdle/include -I$S/libsimdle/include
add librabin $S/librabin/src/rabin.c "$CC" -I$S/librabin/include
add rabin-native $S/rabin-native/binding.c "$CC" $JS -I$S/librabin/include
total=$(wc -l < "$list")
xargs -d '\n' -P "${JOBS:-4}" -I{} sh -c '{}' < "$list" || true
made=$(find "$OUT" -name '*.o' | wc -l); echo "compiled $made of $total"; [ "$made" = "$total" ]
