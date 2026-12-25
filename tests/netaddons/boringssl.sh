#!/bin/bash
# BoringSSL's own crypto_test and ssl_test on the host, in parts side by side. Needs SHIM, and build/boringssl with both programs:
#   cmake -S src/boringssl -B build/boringssl -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/bare/cmake/wasix.cmake
#   cmake --build build/boringssl --target crypto_test ssl_test
# PARTS: how many parts of crypto_test run at once (3). LIMIT: seconds for one part (1800). Logs in build/netaddons/.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); PARTS=${PARTS:-3}; LIMIT=${LIMIT:-1800}
out=$ROOT/build/netaddons; mkdir -p "$out"
run () { # <log name> <program> <shards> <index>
  # The tests read their vectors by paths from the root of the source.
  local work; work=$(mktemp -d); mkdir "$work/tmp"; cp -r "$ROOT/src/boringssl/crypto" "$ROOT/src/boringssl/third_party" "$ROOT/src/boringssl/pki" "$ROOT/src/boringssl/ssl" "$work/"
  timeout "$LIMIT" "$ROOT/scripts/run.sh" --dir "$work" --env GTEST_TOTAL_SHARDS=$3 --env GTEST_SHARD_INDEX=$4 "$ROOT/build/boringssl/$2.wasm" > "$out/$1.log" 2>&1
  echo "$1: exit $?"; rm -rf "$work"
}
for ((i = 0; i < PARTS; i++)); do run crypto_test-$i crypto_test $PARTS $i & done
run ssl_test ssl_test 1 0 &
wait
bad=0
for log in "$out"/crypto_test-*.log "$out"/ssl_test.log; do
  grep -E '^\[==========\] .* ran|^\[  PASSED  \]|^\[  FAILED  \]|^\[  SKIPPED \]' "$log" | sed "s|^|$(basename "$log" .log): |"
  grep -q '^\[  PASSED  \]' "$log" && ! grep -q '^\[  FAILED  \]' "$log" || bad=1
done
[ $bad = 0 ] && echo "boringssl: PASS" || { echo "boringssl: FAIL"; exit 1; }
