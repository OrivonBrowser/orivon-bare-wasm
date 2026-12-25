#!/bin/bash
# libsodium.sh: libsodium's own test/default, every program, on the host and on this machine's Linux with the same portable defines.
# SHIM names a checkout of orivon-shim. Prints one line per failing program and the two counts; PASS when the host passes what Linux does.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); . "$ROOT/tests/addons/flags.sh"; . "$ROOT/scripts/env.sh"
: "${SHIM:?SHIM names a checkout of orivon-shim}"; B=${OUT:-$ROOT/build/libsodium-test}; T=$S/libsodium/test/default; J=${JOBS:-4}
[ -f "$S/libsodium/src/libsodium/include/sodium/version.h" ] || cp "$S/libsodium/builds/msvc/version.h" "$S/libsodium/src/libsodium/include/sodium/version.h"
mkdir -p "$B/wasix/obj" "$B/linux/obj"
INC="-I$S/libsodium/src/libsodium/include"; PRIV="$INC -I$S/libsodium/src/libsodium/include/sodium"
lib () { local kind=$1 cc=$2 ar=$3; sodium_sources | xargs -P "$J" -I{} sh -c "o=$B/$kind/obj/\$(basename {} .c).o; $cc -O2 $SODIUM_CFLAGS $(echo $SODIUM_DEFS) $PRIV -c {} -o \$o" || exit 1; rm -f "$B/$kind/libsodium.a"; $ar rcs "$B/$kind/libsodium.a" "$B/$kind/obj"/*.o; }
lib wasix wasixcc wasixar; lib linux gcc ar
one () {
  local kind=$1 c=$2 n; n=$(basename "$c" .c); local cc=gcc out=$B/$1/$n
  [ "$kind" = wasix ] && { cc=wasixcc; out=$out.wasm; }
  $cc -O2 -DTEST_SRCDIR='"."' -DSODIUM_STATIC=1 $(echo $SODIUM_DEFS) $INC -I"$S/libsodium/src/libsodium/include/sodium" -I"$T/../quirks" "$c" "$B/$kind/libsodium.a" -lpthread -o "$out" > "$B/$kind/$n.log" 2>&1 || { echo "$n BUILD"; return; }
  local d; d=$(mktemp -d); cp "$T/$n.exp" "$d/" 2>/dev/null
  if [ "$kind" = wasix ]; then timeout 180 "$ROOT/scripts/run.sh" --dir "$d" "$out" >> "$B/$kind/$n.log" 2>&1; else (cd "$d" && timeout 180 "$out" >> "$B/$kind/$n.log" 2>&1); fi
  local rc=$?; rm -rf "$d"; [ $rc = 0 ] && echo "$n ok" || echo "$n rc$rc"
}
export -f one; export B T S ROOT SHIM SODIUM_DEFS SODIUM_CFLAGS INC
for kind in linux wasix; do
  ls "$T"/*.c | xargs -P "$J" -I{} bash -c "one $kind {}" | sort > "$B/$kind.txt"
  echo "$kind: $(grep -c ' ok$' "$B/$kind.txt") of $(wc -l < "$B/$kind.txt")"; grep -v ' ok$' "$B/$kind.txt" | sed "s/^/  $kind /"
done
if [ -z "$(comm -23 <(grep ' ok$' "$B/linux.txt") <(grep ' ok$' "$B/wasix.txt"))" ]; then echo PASS; else echo FAIL; exit 1; fi
