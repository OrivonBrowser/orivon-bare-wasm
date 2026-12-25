#!/bin/bash
# compiled.sh: a worker's scripts run from the bytecode that `bare --compile` made of them, and the worker cannot tell; a file that is cut short, of another engine or of other
# scripts takes nothing away. BARE names another program to try. Needs SHIM.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; mkdir "$work/app"; failed=0
check () { # name, wanted, got
  if [ "$2" = "$3" ]; then echo "$1: ok"; else failed=1; echo "$1: wrong"; diff <(echo "$2") <(echo "$3"); fi
}
run () { timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$@" 2>&1; }
cat > "$work/app/main.js" <<'JS'
const lib = require('./lib')
console.log(lib.name(), lib.shape.toString().length, module.filename, Bare.argv.slice(2).join())
try { lib.fails() } catch (err) { console.log(err.stack.split('\n').slice(0, 3).join('\n')) }
console.log('seen', require('./env')('BARE_COMPILED'))
import('./part.mjs').then((part) => console.log(part.default(), part.where), (err) => console.log(err.message))
JS
cat > "$work/app/lib.js" <<'JS'
exports.name = function name () { return `lib ${__filename}` }
exports.shape = (a, b = 'ü') => { /* kept as it is written */ return a + b }

exports.fails = () => {
  throw new RangeError('on line 5')
}
JS
echo "const env = require('bare-os').getEnv; module.exports = (name) => env(name) === undefined ? 'nothing' : 'it'" > "$work/app/env.js"
cat > "$work/app/part.mjs" <<'JS'
import { two } from './two.mjs'
export const where = import.meta.url
export default () => `part ${two}`
JS
echo "export const two = 2" > "$work/app/two.mjs"
node "$ROOT/tests/lay-modules.mjs" "$work" bare-os > /dev/null || { echo "compiled: FAIL"; exit 1; }

entries () { node -p "const b = require('fs').readFileSync('$work/$1'); b.toString('latin1', 0, 8) + ' ' + b.readUInt32LE(8)"; }
from_text=$(run "$BARE" /app/main.js one two)
check "it says what it should" "lib /app/lib.js $(node -p "require('$work/app/lib.js').shape.toString().length") /app/main.js one,two" "$(echo "$from_text" | head -1)"
run "$BARE" --compile /app/main.js /app/main.compiled || failed=1
count=$(entries app/main.compiled | cut -d' ' -f2)
[ "${count:-0}" -ge 5 ] && echo "the scripts and modules are in the file: ok ($count)" || { failed=1; echo "the scripts and modules are in the file: wrong ($count)"; }
check "from bytecode" "$from_text" "$(run --env BARE_COMPILED=/app/main.compiled "$BARE" /app/main.js one two)"
run --env BARE_COMPILED=/app/main.compiled "$BARE" --compile /app/main.js /app/left.compiled || failed=1
check "nothing was left to compile" "bareqjs1 0" "$(entries app/left.compiled)"

node -e "
const fs = require('fs'); const whole = fs.readFileSync('$work/app/main.compiled'); const put = (name, bytes) => fs.writeFileSync('$work/app/' + name + '.compiled', bytes)
put('short', whole.subarray(0, whole.length - 100)); put('empty', Buffer.alloc(0)); put('text', Buffer.from('no such file at all, but long enough to have a head'))
// The engine's own numbers end each entry's bytecode.
const other = Buffer.from(whole); const count = other.readUInt32LE(8)
for (let i = 0; i < count; i++) { const at = 16 + i * 24; other[other.readUInt32LE(at + 16) + other.readUInt32LE(at + 20) - 1] ^= 1 }
put('other-engine', other)
const beyond = Buffer.from(whole); beyond.writeUInt32LE(0xfffffff0, 16 + 16); put('beyond', beyond)
"
for file in short empty text other-engine beyond missing; do
  check "a file that is $file" "$from_text" "$(run --env BARE_COMPILED=/app/$file.compiled "$BARE" /app/main.js one two)"
done
sed -i 's/on line 5/on line five/' "$work/app/lib.js"
check "a script that has changed" "${from_text/on line 5/on line five}" "$(run --env BARE_COMPILED=/app/main.compiled "$BARE" /app/main.js one two)"
[ $failed = 0 ] && echo "compiled: PASS" || echo "compiled: FAIL"
exit $failed
