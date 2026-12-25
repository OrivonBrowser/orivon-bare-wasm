#!/bin/bash
# c-ares' own test program (arestest) on the host. Needs SHIM, wasixcc on PATH (scripts/env.sh), build/c-ares and, for googletest, build/boringssl:
#   cmake -S src/c-ares -B build/c-ares -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/bare/cmake/wasix.cmake && cmake --build build/c-ares
# The live tests ask outside servers and are left out by name. FILTER replaces the gtest filter, PARTS the parts run at once (4). Logs in build/netaddons/.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); . "$ROOT/scripts/env.sh"
: "${SHIM:?SHIM names a checkout of orivon-shim}"
C=$ROOT/src/c-ares; B=$ROOT/build/netaddons; G=$ROOT/src/boringssl/third_party/googletest; PARTS=${PARTS:-4}; FILTER=${FILTER:--*LiveTest*:*.Live*}
# On a computer with no IPv6 the IPv6 cases fail in any build.
node -e "const s=require('dgram').createSocket('udp6');s.on('error',()=>process.exit(1));s.bind(0,'::1',()=>process.exit(0))" || {
  FILTER="$FILTER:*ipv6*:*IPv6*:*V6*"; echo "no IPv6 here: the IPv6 cases are left out"; }
mkdir -p "$B/ares-obj"
INC="-DCARES_STATICLIB -DHAVE_CONFIG_H -I$C/include -I$ROOT/build/c-ares -I$C/src/lib -I$C/src/lib/include -I$C/test -I$G/googletest/include -I$G/googlemock/include"
for f in $(sed -n '/^TESTSOURCES/,/^$/p' "$C/test/Makefile.inc" | grep -oE '[a-z0-9-]+\.cc'); do echo "$f"; done |
  xargs -P 4 -I{} sh -c "[ $B/ares-obj/{}.o -nt $C/test/{} ] || wasix++ -O1 -std=gnu++17 $INC -c $C/test/{} -o $B/ares-obj/{}.o" || { echo "c-ares: FAIL (compile)"; exit 1; }
wasix++ "$B"/ares-obj/*.o "$ROOT/build/c-ares/lib/libcares.a" "$ROOT/build/boringssl/libboringssl_gtest.a" -lpthread -Wl,-z,stack-size=8388608 -o "$B/arestest.wasm" ||
  { echo "c-ares: FAIL (link)"; exit 1; }
for ((i = 0; i < PARTS; i++)); do
  ( work=$(mktemp -d); mkdir "$work/tmp"; timeout ${LIMIT:-900} "$ROOT/scripts/run.sh" --dir "$work" --env GTEST_TOTAL_SHARDS=$PARTS --env GTEST_SHARD_INDEX=$i "$B/arestest.wasm" "--gtest_filter=$FILTER" > "$B/arestest-$i.log" 2>&1
    echo "arestest-$i: exit $?"; rm -rf "$work" ) &
done
wait
bad=0
for ((i = 0; i < PARTS; i++)); do
  grep -E '^\[==========\] .* ran|^\[  PASSED  \]|^\[  FAILED  \]|^\[  SKIPPED \]' "$B/arestest-$i.log" | sed "s|^|$i: |"
  grep -q '^\[  PASSED  \]' "$B/arestest-$i.log" && ! grep -q '^\[  FAILED  \]' "$B/arestest-$i.log" || bad=1
done
[ $bad = 0 ] && echo "c-ares: PASS" || { echo "c-ares: FAIL"; exit 1; }
