#!/bin/bash
# fetch.sh: lays the headers that compile x86 and ARM vector code for WebAssembly's 128-bit vectors in include/compat/, from
# Emscripten (MIT or NCSA) and SIMDe (MIT) at pinned commits, patches/ applied, with compat/ (this folder's own headers) beside them.
# source.sh runs it. The archives stay in build/portable/dl and are taken again only when a checksum does not match.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../.." && pwd); WORK=$ROOT/build/portable
EMSCRIPTEN=8a4769663e53a3b44b1da03809cb079b45e032a4   # emscripten 7.0.5
EMSCRIPTEN_SUM=0211fd3ae52e53abd2fc69a65deea2b5c5e07b3e335729919f3c3612d9fc7439
SIMDE=2a00b791016f71a2f49e2a51553e53987ad28a58        # simde v0.8.4
SIMDE_SUM=b1ad4831296ecf34eeabe213008cb31411a2f934b561ce9bb28c9b36644dda47
OUT=$HERE/include/compat
stamp=$(cat "$0" "$HERE"/patches/*.patch "$HERE"/compat/*.* "$HERE"/compat/*/* | sha256sum | cut -d' ' -f1)
[ "$(cat "$OUT/.stamp" 2> /dev/null)" = "$stamp" ] && exit 0
get () { # name repository commit sum
  local file=$WORK/dl/$1.tgz
  echo "$4  $file" | sha256sum -c --status 2> /dev/null && return 0
  mkdir -p "$WORK/dl"
  curl -sSfL --retry 4 -m 600 -o "$file" "https://codeload.github.com/$2/tar.gz/$3"
  echo "$4  $file" | sha256sum -c --status || { echo "portable: $1 does not have the pinned checksum" >&2; rm -f "$file"; exit 1; }
}
get emscripten emscripten-core/emscripten $EMSCRIPTEN $EMSCRIPTEN_SUM
get simde simd-everywhere/simde $SIMDE $SIMDE_SUM
rm -rf "$WORK/src" "$OUT"; mkdir -p "$WORK/src/emscripten" "$WORK/src/simde" "$OUT/x86" "$OUT/neon"
tar xzf "$WORK/dl/emscripten.tgz" -C "$WORK/src/emscripten" --strip-components=1 --wildcards '*/system/include/compat/*intrin.h' '*/LICENSE'
tar xzf "$WORK/dl/simde.tgz" -C "$WORK/src/simde" --strip-components=1 --wildcards '*/simde/*' '*/COPYING'
for patch in "$HERE"/patches/*.patch; do (cd "$WORK/src/emscripten" && patch -s -p1 < "$patch"); done
cp "$WORK/src/emscripten"/system/include/compat/*intrin.h "$OUT/x86/"
# Written as the compiler's own functions: a program may have made macros of the plain names, which gcc's headers never use (Eigen's tests do).
sed -i -E 's/(^|[^A-Za-z0-9_])(isnan|isinf|fabsf?|lrintf?|llrintf?|sqrtf?|rintf?|nearbyintf?)\(/\1__builtin_\2(/g' "$OUT"/x86/*intrin.h
cp "$WORK/src/emscripten/LICENSE" "$OUT/x86/LICENSE.emscripten"
cp -r "$WORK/src/simde/simde" "$OUT/simde"; cp "$WORK/src/simde/COPYING" "$OUT/simde/COPYING"
rm -rf "$OUT/simde/mips" "$OUT/simde/arm/sve" "$OUT/simde/arm/sve.h"
cp -r "$HERE"/compat/. "$OUT/"
echo "$stamp" > "$OUT/.stamp"
echo "portable: vector headers laid in $OUT"
