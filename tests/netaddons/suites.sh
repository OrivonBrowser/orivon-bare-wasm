#!/bin/bash
# The own test.js of bare-tls, bare-crypto, bare-dns, bare-zlib, bare-tcp and bare-dgram, in bare.wasm and, with IN=native BARE_NATIVE=<a native bare>, on this
# machine with the published prebuilds, which is what bare.wasm has to match. Needs SHIM for bare.wasm. PACKAGES picks some, PROGRAM another program.
# The tests also require bare-os, bare-fs and bare-thread: the program must have them linked in. Logs and folders in OUT (build/netaddons/suites).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); S=$ROOT/src; PROGRAM=${PROGRAM:-$ROOT/dist/bare.wasm}
. "$ROOT/tests/program.sh"; runs_in "$PROGRAM"
kind=wasm; [ -n "${BARE_NATIVE:-}" ] && kind=native; B=${OUT:-$ROOT/build/netaddons/suites}/$kind
mkdir -p "$B"
one () { # <package>
  local name=$1 d=$B/$1 v
  rm -rf "$d"; cp -a "$S/$name" "$d" || { echo "$name: no source"; return; }; rm -rf "$d/.git" "$d/node_modules"
  node "$ROOT/tests/netaddons/leave-out.mjs" "$d/test.js" > "$B/$name.left-out"
  sed "s|^|$name |" "$B/$name.left-out"
  node "$ROOT/tests/pin-linked.mjs" "$d" > /dev/null
  (cd "$d" && npm i --no-audit --no-fund --ignore-scripts > npm.log 2>&1) || { echo "$name: npm failed, $d/npm.log"; return; }
  node "$ROOT/tests/pin-linked.mjs" --check "$d" || return
  if [ $kind = native ]; then
    v=$(node -p "require('$d/package.json').version")
    curl -sSfL "$(npm view "$name@$v" dist.tarball)" | tar xz -C "$d" --strip-components=1 package/prebuilds || { echo "$name: no prebuilds"; return; }
    (cd "$d" && timeout ${LIMIT:-600} "$BARE_NATIVE" test.js > "$B/$name.log" 2>&1)
  else
    timeout ${LIMIT:-600} "$ROOT/scripts/run.sh" --dir "$d" "$PROGRAM" /test.js > "$B/$name.log" 2>&1
  fi
  echo "$name $kind: status $? ok=$(grep -cE '^ok ' "$B/$name.log") not-ok=$(grep -cE '^not ok ' "$B/$name.log") $(grep -E '^# (tests|asserts) =' "$B/$name.log" | tr '\n' ' ')"
}
for name in ${PACKAGES:-bare-zlib bare-crypto bare-dns bare-tcp bare-dgram bare-tls}; do one "$name"; done | tee "$B/lines"
if grep -q ': status [0-9]' "$B/lines" && ! grep -qvE ': status 0 ok=[1-9][0-9]* not-ok=0 |^[a-z-]+ (left out|skipped)|left out' "$B/lines"; then echo "PASS in $RAN"; else echo "FAIL in $RAN"; fi
