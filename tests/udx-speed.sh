#!/bin/bash
# udx-speed.sh: how fast UDX carries bytes between two programs over this computer's loopback, every byte compared, and how many round trips to the host's
# kernel each end makes for a megabyte. Needs npm, and SHIM as scripts/run.sh does; the round trips are counted by a host that knows ORIVON_WASIX_COUNT.
#   WRITER, READER   `native` runs that end in BARE_NATIVE, a native bare, with the published prebuild
#   MB, RUNS         megabytes a run (100), and how many runs (10)
#   LOSS             of a hundred datagrams, how many are lost, each way (0)
#   LEAST            the middle speed below which it fails, in MB/s (none)
#   CALLS=1          names the calls most often made
#   BARE             another program to try (dist/bare.wasm)
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); export ROOT SHIM BARE=${BARE:-$ROOT/dist/bare.wasm} APP=${CACHE:-$ROOT/build/udx-speed}
: "${SHIM:?SHIM names a checkout of orivon-shim}"
case " ${WRITER:-} ${READER:-} " in *" native "*) export BARE_NATIVE=${BARE_NATIVE:?BARE_NATIVE names a native bare} ;; esac
mkdir -p "$APP"
if [ "$(node "$ROOT/tests/pin-linked.mjs" "$APP" udx-native@linked)" != same ] || [ ! -e "$APP/.done" ]; then
  rm -rf "$APP/.done" "$APP/node_modules" "$APP/package-lock.json"
  (cd "$APP" && npm i --no-audit --no-fund --ignore-scripts > npm.log 2>&1) || { tail -n 5 "$APP/npm.log"; echo "udx-speed: FAIL"; exit 1; }
  touch "$APP/.done"
fi
cp "$ROOT/tests/udx-speed/peer.js" "$APP/"
said=$(node "$ROOT/tests/udx-speed/run.mjs"); status=$?; echo "$said"
speed=$(sed -n 's/.*: middle \([0-9.]*\) MB.*/\1/p' <<< "$said")
[ $status = 0 ] && [ -n "$speed" ] && awk "BEGIN { exit !($speed >= ${LEAST:-0}) }" || { echo "udx-speed: FAIL"; exit 1; }
echo "udx-speed: PASS"
