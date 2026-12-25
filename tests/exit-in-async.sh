#!/bin/bash
# Bare.exit() inside an async function, a promise job or a promise executor ends the program with its code: no handler of that promise runs.
# BARE names another program to try. Needs SHIM, as scripts/run.sh does.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cat > "$work/awaited.js" <<'JS'
async function main () { await 1; console.log('before'); Bare.exit(0); console.log('after') }
main().catch(() => { console.log('caught'); Bare.exit(1) })
JS
cat > "$work/called.js" <<'JS'
async function f () { Bare.exit(2) }
f().catch(() => console.log('caught'))
console.log('after')
JS
cat > "$work/then.js" <<'JS'
Promise.resolve().then(() => Bare.exit(3)).then(() => console.log('after'), () => console.log('caught'))
JS
cat > "$work/executor.js" <<'JS'
new Promise(() => Bare.exit(4)).catch(() => console.log('caught'))
console.log('after')
JS
failed=0
check() { # name, wanted status, wanted output
  local out status
  out=$(timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$BARE" "/$1.js" 2>&1); status=$?
  if [ $status = "$2" ] && [ "$out" = "$3" ]; then echo "$1: ok"; else failed=1; echo "$1: status $status, wanted $2"; echo "$out"; fi
}
check awaited 0 before
check called 2 ''
check then 3 ''
check executor 4 ''
[ $failed = 0 ] && echo "exit-in-async: PASS" || echo "exit-in-async: FAIL"
exit $failed
