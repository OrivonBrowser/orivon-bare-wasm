#!/bin/bash
# lay.sh: lays the helper of page/storage/ out in build/storage/, beside the packages it requires: as the tests run it, and as packaging/page.mjs
# bundles it. The add-ons' packages are those of the program in dist/; their plain JavaScript dependencies come from npm.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); D=$ROOT/build/storage
rm -rf "$D"; mkdir -p "$D/page/storage" "$D/plugin/runtime/page/storage" "$D/node_modules"
cp "$ROOT/page/storage/helper.js" "$D/page/storage/"
cp "$ROOT/plugin/runtime/page/storage/wire.cjs" "$D/plugin/runtime/page/storage/"
# The plain JavaScript they require comes from npm; the add-ons' own packages are the linked versions.
(cd "$D" && echo '{}' > package.json && npm i --no-audit --no-fund --ignore-scripts --legacy-peer-deps bare-fs@4.10.0 require-addon > npm.log 2>&1)
for name in "$ROOT"/dist/packages/*; do rm -rf "$D/node_modules/$(basename "$name")"; cp -r "$name" "$D/node_modules/"; done
ls "$D/node_modules" | tr '\n' ' '; echo
