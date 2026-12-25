#!/bin/bash
# m3-addons.sh: udx-native's and sodium-native's own JavaScript suites in bare.wasm. The program runs each test file from the
# package's folder, mounted as its `/`, with the add-ons linked into it. Needs scripts/env.sh's node, `node scripts/fetch.mjs udx-native sodium-native`, and SHIM. PASS only when every
# file ends with status 0 and reports no failed test. IN=native BARE_NATIVE=<a native bare> runs the same files on this machine instead,
# with the published prebuilds, which is what bare.wasm has to match. PACKAGES=<names> picks others of src/ (quickbit-native simdle-native rabin-native).
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); S=$ROOT/src; B=${OUT:-$ROOT/build/m3}; PROGRAM=${PROGRAM:-$ROOT/dist/bare.wasm}
. "$ROOT/tests/program.sh"; runs_in "$PROGRAM"
mkdir -p "$B"
bad=0
for name in ${PACKAGES:-udx-native sodium-native}; do
  d=$B/$name; rm -rf "$d"; cp -a "$S/$name" "$d" || { echo "$name: no source"; bad=1; continue; }; rm -rf "$d/.git"
  node "$ROOT/tests/pin-linked.mjs" "$d" > /dev/null
  (cd "$d" && npm i --no-audit --no-fund --ignore-scripts > npm.log 2>&1) || { echo "$name: npm failed"; bad=1; continue; }
  node "$ROOT/tests/pin-linked.mjs" --check "$d" || { bad=1; continue; }
  if [ -n "${BARE_NATIVE:-}" ]; then
    v=$(node -p "require('$d/package.json').version")
    curl -sSfL "$(npm view "$name@$v" dist.tarball)" | tar xz -C "$d" --strip-components=1 package/prebuilds || { echo "$name: no prebuilds"; bad=1; continue; }
  fi
  # A kernel without IPv6 ends a udx file at its first IPv6 test, natively too: both sides then leave the same ones out.
  [ "$name" = udx-native ] && ! node -e "const s=require('dgram').createSocket('udp6');s.on('error',()=>process.exit(1));s.bind(0,'::1',()=>process.exit(0))" && "$ROOT/tests/addons/skip-ipv6.sh" "$d"
  files=$(cd "$d" && if [ -d test ] && [ "$name" = udx-native ]; then ls test/*.js | grep -v '/all.js$'; else ls test.js test.mjs 2>/dev/null; fi)
  for f in $files; do
    log=$B/$name-$(basename "${f%.*}").log
    if [ -n "${BARE_NATIVE:-}" ]; then (cd "$d" && timeout 600 "$BARE_NATIVE" "$f" > "$log" 2>&1); else timeout 600 "$ROOT/scripts/run.sh" --dir "$d" "$PROGRAM" "/$f" > "$log" 2>&1; fi
    rc=$?; tally=$(grep -E '^# (tests|asserts) =' "$log" | tr '\n' ' ')
    echo "$name $f: status $rc ${tally:-no tally}"
    { [ $rc = 0 ] && [ -n "$tally" ] && ! grep -q '^not ok' "$log"; } || bad=1
  done
done
[ $bad = 0 ] && echo "PASS in $RAN" || { echo "FAIL in $RAN"; exit 1; }
