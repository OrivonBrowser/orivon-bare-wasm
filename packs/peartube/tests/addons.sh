#!/bin/bash
# addons.sh [add-on...]: each add-on's own JavaScript test (test/addon.test.js of its source, the soulseek and ubit ones) in the pack's program, and
# the same under native Bare with the add-on's published prebuild when NATIVE_BARE names a `bare` binary. Needs SHIM, and the pack built.
set -u
PACK=$(cd "$(dirname "$0")/.." && pwd); ROOT=$(cd "$PACK/../.." && pwd); PROGRAM=${PROGRAM:-$PACK/dist/bare.wasm}
[ $# -gt 0 ] || set -- peartube-soulseek-bare peartube-ubit-bare
failed=0
for addon in "$@"; do
  work=$(mktemp -d); mkdir -p "$work/$addon/test" "$work/tmp"
  cp "$ROOT/src/$addon/test/addon.test.js" "$work/$addon/test/"
  node "$ROOT/tests/lay-modules.mjs" "$work" bare-net bare-fs bare-os bare-path bare-zlib bare-assert bare-events b4a > /dev/null || exit 1
  cp -R "$PACK/dist/packages/$addon/." "$work/$addon/"
  timeout 120 "$ROOT/scripts/run.sh" --dir "$work" --env TMPDIR=/tmp "$PROGRAM" "/$addon/test/addon.test.js" > "$work/out" 2>&1; status=$?
  if [ $status = 0 ]; then echo "PASS $addon (bare.wasm)"; else failed=1; echo "FAIL $addon (bare.wasm): status $status"; tail -20 "$work/out"; fi
  if [ -n "${NATIVE_BARE:-}" ]; then
    # Its own folder: native Bare needs its modules as npm installs them, with their prebuilds.
    cp -R "$ROOT/src/$addon" "$work/native-addon"; rm -rf "$work/native-addon/.git"
    (cd "$work/native-addon" && npm install --ignore-scripts --no-audit --no-fund > /dev/null 2>&1)
    (cd "$work/native-addon" && TMPDIR=$work/tmp timeout 120 "$NATIVE_BARE" test/addon.test.js) > "$work/native" 2>&1; status=$?
    if [ $status = 0 ]; then echo "PASS $addon (native)"; else failed=1; echo "FAIL $addon (native): status $status"; tail -20 "$work/native"; fi
  fi
  rm -rf "$work"
done
exit $failed
