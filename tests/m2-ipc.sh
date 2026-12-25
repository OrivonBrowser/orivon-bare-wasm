#!/bin/bash
# M2: a message goes through Bare.IPC, descriptor 3, and back; first from a program that starts this one, then from the host itself. Files open by absolute
# and by relative path meanwhile. BARE names another program to try. Needs SHIM, and wasixcc (scripts/env.sh).
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
mkdir "$work/app"; cp "$BARE" "$work/bare.wasm"
cat > "$work/app/worker.js" <<'JS'
const path = require('bare-path')
const beside = require('./beside')
let first = true
Bare.IPC.on('data', (data) => {
  if (!first) return Bare.IPC.write(data)
  first = false
  console.log('got', data.toString(), 'and', beside.text, 'in', path.basename(__filename), Bare.argv.slice(2).join())
  Bare.IPC.write('pong')
})
Bare.IPC.on('end', () => console.log('the host closed its end'))
Bare.on('exit', () => console.log('exit'))
JS
echo "exports.text = 'a file opened with a stream at 3'" > "$work/app/beside.js"
node "$ROOT/tests/lay-modules.mjs" "$work" bare-path > /dev/null
"${WASIXCC:-wasixcc}" -O1 "$ROOT/tests/ipc-host.c" -o "$work/ipc-host.wasm" 2> "$work/cc" || { cat "$work/cc"; echo "m2-ipc: FAIL"; exit 1; }

failed=0
check() { # name, wanted, got
  if [ "$2" = "$3" ]; then echo "$1: ok"; return; fi
  failed=1; echo "$1: wrong"; diff <(echo "$2") <(echo "$3")
}
said="got ping and a file opened with a stream at 3 in worker.js one,two"
for path in /app/worker.js app/worker.js; do
  check "from a parent, $path" "exit
from the program: pong
$said
the host closed its end
the program ended with 0" "$(timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$work/ipc-host.wasm" /bare.wasm $path one two 2>&1 | sort)"
done
check "from the host" "3145728 bytes came back as they were sent
exit
from the program: pong
$said
the host closed its end
the program ended with 0
then 0 bytes: the program closed its end" "$(timeout 60 node --experimental-wasm-exnref "$ROOT/tests/ipc-host.mjs" "$work" "$BARE" /app/worker.js one two 2>&1 | sort)"
# With no stream given: no Bare.IPC, the program ends by itself, and no file it opens is number 3, which stays held.
printf 'console.log(Bare.IPC, require("bare-fs").openSync("alone.js") > 3)\n' > "$work/alone.js"
node "$ROOT/tests/lay-modules.mjs" "$work" bare-fs > /dev/null
check "with no stream" "null true" "$(timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$BARE" /alone.js 2>&1)"
[ $failed = 0 ] && echo "m2-ipc: PASS" || echo "m2-ipc: FAIL"
exit $failed
