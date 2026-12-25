#!/bin/bash
# M1: `bare.wasm hello.js` prints. BARE names another program to try (dist/bare.wasm). Needs SHIM, as scripts/run.sh does.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cat > "$work/hello.js" <<'JS'
const path = require('bare-path')
console.log(`hello from ${Bare.platform}-${Bare.arch}`, path.basename(__filename), Bare.argv.slice(2).join(' '))
JS
mkdir "$work/node_modules"; cp -rL "$ROOT/src/bare-path" "$work/node_modules/"
timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$BARE" /hello.js one two > "$work/out" 2> "$work/err"
code=$?
want="hello from wasix-wasm32 hello.js one two"
if [ $code = 0 ] && [ "$(cat "$work/out")" = "$want" ]; then echo "m1-print: PASS"; exit 0; fi
echo "exit code $code, wanted 0"; echo "wanted: $want"; echo "stdout:"; cat "$work/out"; echo "stderr:"; tail -30 "$work/err"
echo "m1-print: FAIL"; exit 1
