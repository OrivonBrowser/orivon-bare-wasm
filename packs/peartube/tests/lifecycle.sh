#!/bin/bash
# lifecycle.sh: lifecycle-app.js in the pack's program (and in native Bare with NATIVE_BARE): it must say LIFECYCLE_OK and end with status 0
# within a minute. Needs SHIM, and the pack built.
set -u
PACK=$(cd "$(dirname "$0")/.." && pwd); ROOT=$(cd "$PACK/../.." && pwd); PROGRAM=${PROGRAM:-$PACK/dist/bare.wasm}
all=$(mktemp -d); trap 'rm -rf "$all"' EXIT; failed=0
mkdir -p "$all/wasm/tmp"; cp "$PACK/tests/lifecycle-app.js" "$all/wasm/"
node "$ROOT/tests/lay-modules.mjs" "$all/wasm" bare-net bare-assert bare-buffer > /dev/null || exit 1
for each in peartube-soulseek-bare peartube-ubit-bare; do cp -R "$PACK/dist/packages/$each" "$all/wasm/node_modules/"; done
report() { if [ "$1" = 0 ] && grep -q LIFECYCLE_OK "$all/out"; then echo "PASS lifecycle ($2)"; else failed=1; echo "FAIL lifecycle ($2): status $1"; fi; cat "$all/out"; }
timeout 60 "$ROOT/scripts/run.sh" --dir "$all/wasm" --env TMPDIR=/tmp "$PROGRAM" /lifecycle-app.js > "$all/out" 2>&1; report $? bare.wasm
if [ -n "${NATIVE_BARE:-}" ]; then
  mkdir -p "$all/native"; cp "$PACK/tests/lifecycle-app.js" "$all/native/"
  (cd "$all/native" && npm install --no-save --ignore-scripts --no-audit --no-fund bare-net bare-assert bare-buffer > /dev/null 2>&1)
  for each in peartube-soulseek-bare peartube-ubit-bare; do cp -R "$ROOT/src/$each" "$all/native/node_modules/$each"; rm -rf "$all/native/node_modules/$each/.git"; done
  timeout 60 "$NATIVE_BARE" "$all/native/lifecycle-app.js" > "$all/out" 2>&1; report $? native
fi
exit $failed
