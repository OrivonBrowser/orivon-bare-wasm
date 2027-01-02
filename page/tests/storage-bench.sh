#!/bin/bash
# storage-bench.sh: page/tests/storage-bench.cjs natively, over the page's stand-ins, and in a worker of bare.wasm. Needs what storage-suites.sh needs.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); W=$ROOT/build/storage-tests/hypercore
[ -e "$W/.laid" ] || { echo "no $W: page/tests/storage-suites.sh hypercore makes it"; exit 1; }
cp "$ROOT/page/tests/storage-bench.cjs" "$W/bench.cjs"
# The folder is hypercore itself: it is laid as the package too.
mkdir -p "$W/node_modules/hypercore" && cp -r "$W/index.js" "$W/lib" "$W/package.json" "$W/node_modules/hypercore/"
for mode in native page; do
  d=$(mktemp -d); echo "== $mode"
  (cd "$W" && PAGE=$([ $mode = page ] && echo 1) node --no-warnings bench.cjs "$d"); rm -rf "$d"
done
# In a worker the add-ons are the program's own: the packages' bindings as published.
d=$(mktemp -d); mkdir -p "$d/node_modules"; cp -r "$W/node_modules/." "$d/node_modules/"; cp "$ROOT/page/tests/storage-bench.cjs" "$d/bench.js"
for one in "$ROOT"/dist/packages/*; do rm -rf "$d/node_modules/$(basename "$one")"; cp -r "$one" "$d/node_modules/"; done
echo "== worker"
: | timeout 900 "$ROOT/scripts/run.sh" --dir "$d" "$ROOT/dist/bare.wasm" /bench.js /data; rm -rf "$d"
