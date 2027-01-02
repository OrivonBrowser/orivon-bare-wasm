#!/bin/bash
# held.sh: a worker started with --wait, before its command line is known, is the worker a plain start makes, and runs nothing of its bundle until the order is read.
# BARE names another program to try. Needs SHIM.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; mkdir "$work/app"; failed=0
check () { if [ "$2" = "$3" ]; then echo "$1: ok"; else failed=1; echo "$1: wrong"; diff <(echo "$2") <(echo "$3"); fi; }
# The frames inside Bare, at the bottom of a trace, are of other functions.
run () { timeout 60 "$ROOT/scripts/run.sh" --dir "$work" --argv0 bare "$BARE" "$@" 2>&1 | grep -v '^ *at .*(bare:\|^ *at bare:'; }
# A bundle by hand: a length, a header, the files.
node -e "
const files = {
  '/main.js': \"const lib = require('./lib')\\nconsole.log(lib(), module.filename, require.main === module, Bare.argv.join())\\ntry { console.log(require('/app/beside.js')) } catch (err) { console.log(err.message.split('\\\\n')[0]) }\\nif (Bare.argv[2] === 'fails') throw new Error('as it runs')\\nimport('./part.mjs').then((part) => console.log(part.default))\\n\",
  '/lib.js': \"module.exports = () => 'lib ' + __filename\\n\", '/part.mjs': \"export default import.meta.url\\n\" }
let offset = 0; const list = {}
for (const [name, text] of Object.entries(files)) { list[name] = { offset, length: Buffer.byteLength(text), mode: 420 }; offset += Buffer.byteLength(text) }
const header = JSON.stringify({ version: 0, id: null, main: '/main.js', imports: {}, resolutions: { '/main.js': { './lib': '/lib.js', './part.mjs': '/part.mjs' } }, addons: [], assets: [], files: list })
// The length counts the newline on either side of the header.
require('fs').writeFileSync('$work/app/main.bundle', (Buffer.byteLength(header) + 2) + '\n' + header + '\n' + Object.values(files).join(''))
"
order () { node -e "require('fs').writeFileSync('$work/order', JSON.stringify(['bare', ...process.argv.slice(1)]))" -- "$@"; }
same () { # name, args
  local name=$1; shift; order "$@"
  check "$name" "$(run "$@")" "$(run --wait /order /app/main.bundle /app/main.bundle)"
}
# Two equal errors would pass every comparison below.
order /app/main.bundle one
check "a plain start runs the bundle" "lib /app/main.bundle/lib.js /app/main.bundle/main.js" "$(run /app/main.bundle one | head -1 | cut -d' ' -f1-3)"
same "it says what a plain start says" /app/main.bundle one 'two words'
echo "module.exports = 'beside'" > "$work/app/beside.js"
echo '{"name":"app"}' > "$work/app/package.json"
same "a package above the bundle that says nothing of its scripts" /app/main.bundle
echo '{"type":"module"}' > "$work/app/package.json"
same "a package above the bundle counts as ever" /app/main.bundle
rm "$work/app/package.json"
same "an error as it runs" /app/main.bundle fails
cp "$work/app/main.bundle" "$work/app/other.bundle"
same "an order for another bundle" /app/other.bundle one
echo 'no bundle' > "$work/app/bad.bundle"; order /app/bad.bundle
check "a bundle that is none" "$(run /app/bad.bundle | head -1)" "$(run --wait /order /app/bad.bundle /app/bad.bundle | head -1)"
echo 'not JSON' > "$work/order"
out=$(run --wait /order /app/main.bundle /app/main.bundle)
check "nothing of the bundle runs without an order" "" "$(grep '^lib' <<< "$out")"
check "and what is wrong with the order is said" "SyntaxError" "$(grep -o 'SyntaxError' <<< "$out" | head -1)"
# The host answers for the app's files only once the order is written: before it is read, only the bytes and what the system has may be opened.
echo '{"name":"app"}' > "$work/app/package.json"; cp "$work/app/main.bundle" "$work/bytes"; order /app/main.bundle
trace=$(ORIVON_WASIX_TRACE=1 timeout 60 "$ROOT/scripts/run.sh" --dir "$work" --argv0 bare "$BARE" --wait /order /app/main.bundle /bytes 2>&1)
# Opened by path are /dev/null, the bytes and the order, and nothing is looked up by path (faccessat, 439) before the order is open.
opened=$(grep -n 'path_open2(2147418114' <<< "$trace" | sed -n 3p | cut -d: -f1)
check "the order is the third file opened" "9 6 6" "$(grep -oE 'path_open2\(2147418114, (1|65537), [0-9]+, [0-9]+' <<< "$trace" | awk '{print $NF}' | head -3 | tr '\n' ' ' | sed 's/ $//')"
check "no file of the app's is asked for before the order" 0 "$(head -n "${opened:-0}" <<< "$trace" | grep -c 'syscall(439,')"
rm "$work/app/package.json"
[ $failed = 0 ] && echo "held: PASS" || echo "held: FAIL"
exit $failed
