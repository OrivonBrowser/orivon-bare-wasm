#!/bin/bash
# hyperdht.sh: hyperdht's own test suite (a DHT of its own on this machine) in Node, natively and over both add-ons of page/build.sh, the last time
# with sockets that open late, as a page's do. Needs suites.sh to have run once, for the packages' prebuilds. PASS or FAIL is its last line. With late
# sockets the machine's port 49737 has to be free: a test reads the port of its first node before it can have moved to another.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); B=$ROOT/build/tests; D=$B/hyperdht
VERSION=6.37.0 COMMIT=8ec8bd2200e26388a10a31b41eb90bf80745f077
if [ ! -d "$D/node_modules" ]; then
  rm -rf "$D" "$B/hyperdht.git"
  git init -q "$B/hyperdht.git" && git -C "$B/hyperdht.git" fetch -q --depth 1 https://github.com/holepunchto/hyperdht $COMMIT || exit 1
  mkdir -p "$D" && git -C "$B/hyperdht.git" archive FETCH_HEAD | tar x -C "$D"
  (cd "$D" && npm i --no-audit --no-fund --ignore-scripts --legacy-peer-deps > npm.log 2>&1) || exit 1
fi
# The add-ons at the version the programs are built from, each choosing its binding as suites.sh has it.
for name in udx-native sodium-native; do
  rm -rf "$D/node_modules/$name"; mkdir -p "$D/node_modules/$name"
  for file in package.json binding.native.js lib index.js prebuilds; do [ ! -e "$B/$name/$file" ] || cp -a "$B/$name/$file" "$D/node_modules/$name/"; done
  echo "module.exports = process.env.PAGE ? require('$ROOT/page/tests/binding-$name.cjs') : require('./binding.native.js')" > "$D/node_modules/$name/binding.js"
done
bad=0
for mode in native page later; do
  (cd "$D" && case $mode in
    native) timeout 900 node test/all.js ;;
    page) PAGE=1 timeout 900 node --no-warnings --experimental-wasm-exnref test/all.js ;;
    later) PAGE=1 LATER=1 timeout 900 node --no-warnings --experimental-wasm-exnref test/all.js ;;
  esac) > "$B/hyperdht-$mode.log" 2>&1 || bad=1
  echo "hyperdht $VERSION $mode: $(grep -E '^# (tests|asserts|time) =' "$B/hyperdht-$mode.log" | tr '\n' ' ')"
  grep '^not ok' "$B/hyperdht-$mode.log"
done
[ $bad = 0 ] && echo PASS || { echo FAIL; exit 1; }
