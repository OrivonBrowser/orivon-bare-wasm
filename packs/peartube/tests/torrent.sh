#!/bin/bash
# torrent.sh: torrent-app.js in the pack's program, against PearTube's own local swarm (fetched at the commit of the add-on). With NATIVE_BARE
# and NATIVE_TORRENT (a built folder of the add-on, its prebuild in prebuilds/) the same under native Bare. Needs SHIM, and the pack built.
set -u
PACK=$(cd "$(dirname "$0")/.." && pwd); ROOT=$(cd "$PACK/../.." && pwd); PROGRAM=${PROGRAM:-$PACK/dist/bare.wasm}
all=$(mktemp -d); trap 'rm -rf "$all"' EXIT; failed=0
curl -sSfL "https://raw.githubusercontent.com/ayooooo123/peartube/d7a2bc1d414f06ce9f06acaa704f983d7f3aae1d/test/e2e_unified/lib/local-torrent-swarm.mjs" -o "$all/swarm.mjs" || exit 1
mkdir -p "$all/wasm/tmp"; cp "$PACK/tests/torrent-app.js" "$all/wasm/"
node "$ROOT/tests/lay-modules.mjs" "$all/wasm" bare-net bare-fs bare-os bare-path bare-assert bare-buffer > /dev/null || exit 1
cp -R "$PACK/dist/packages/peartube-torrent-bare" "$all/wasm/node_modules/"
# binding.js of the add-on asks for require-addon, which is not in the program's own tree.
(cd "$all" && npm pack --silent require-addon@1 > /dev/null && mkdir -p wasm/node_modules/require-addon && tar xzf require-addon-*.tgz -C wasm/node_modules/require-addon --strip-components=1) || exit 1
(cd "$all" && npm pack --silent bare-addon-resolve bare-module-resolve bare-semver > /dev/null; for each in bare-addon-resolve bare-module-resolve bare-semver; do [ -d wasm/node_modules/$each ] || { mkdir -p wasm/node_modules/$each && tar xzf $each-*.tgz -C wasm/node_modules/$each --strip-components=1; }; done)
if node "$PACK/tests/torrent-host.mjs" "$all/swarm.mjs" "$all/wasm" "$ROOT/scripts/run.sh" --dir "$all/wasm" --env TMPDIR=/tmp "$PROGRAM" /torrent-app.js; then echo "PASS torrent (bare.wasm)"; else failed=1; echo "FAIL torrent (bare.wasm)"; fi
if [ -n "${NATIVE_BARE:-}" ] && [ -n "${NATIVE_TORRENT:-}" ]; then
  mkdir -p "$all/native/tmp" "$all/native/node_modules"; cp "$PACK/tests/torrent-app.js" "$all/native/"
  (cd "$all/native" && npm install --no-save --ignore-scripts --no-audit --no-fund bare-net bare-fs bare-os bare-path bare-assert bare-buffer require-addon > /dev/null 2>&1)
  # After the install: npm removes what it did not put there.
  cp -R "$NATIVE_TORRENT" "$all/native/node_modules/peartube-torrent-bare"
  if TMPDIR=$all/native/tmp node "$PACK/tests/torrent-host.mjs" "$all/swarm.mjs" "$all/native" "$NATIVE_BARE" "$all/native/torrent-app.js"; then echo "PASS torrent (native)"; else failed=1; echo "FAIL torrent (native)"; fi
fi
exit $failed
