#!/bin/bash
# precompiled.sh: Bare's own scripts run from the bytecode that the build made of them, at a start and in a thread, and an app cannot tell; where the text is another
# than the bytecode was made of, the text is compiled. A build with the bytecode of another engine stops. The bytecode is the same made by a 32-bit engine.
# Needs SHIM, and scripts/build.sh to have run.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); . "$ROOT/scripts/env.sh"; BARE=${BARE:-$ROOT/dist/bare.wasm}; B=$ROOT/build/bare; S=$(realpath "$ROOT/src")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; failed=0
check() { # name, wanted, got
  if [ "$2" = "$3" ]; then echo "$1: ok"; else failed=1; echo "$1: wrong"; diff <(echo "$2") <(echo "$3"); fi
}
# One word is changed in the program, first where the bytecode has it (a string there stands after its length), then where the text has it (after a quote).
cat > "$work/change.mjs" <<'JS'
import { readFileSync, writeFileSync } from 'node:fs'
const [from, to, ...changes] = process.argv.slice(2)
const bytes = readFileSync(from)
for (const change of changes) {
  const [where, was, is] = change.split('|')
  let count = 0
  for (let at = -1; (at = bytes.indexOf(was, at + 1)) !== -1;) {
    const before = bytes[at - 1]
    if (where === 'bytecode' ? before === was.length * 2 : before === 0x27 || before === 0x22) { bytes.write(is, at); count++ }
  }
  if (count === 0) { console.error(`no ${was} in the ${where}`); process.exit(1) }
}
writeFileSync(to, bytes)
JS
cat > "$work/ask.js" <<'JS'
const ask = `try { new Bare.Thread('a\\0', '') } catch (err) { console.log(err.message, String(Bare.Thread).includes('Filename must not contain null bytes')) }`
new Function(ask)()
new Bare.Thread('/thread.js', ask).join()
JS
said='Filename must not contain NULL bytes'
node "$work/change.mjs" "$BARE" "$work/bytecode.wasm" 'bytecode|--linked|--listed' "bytecode|Filename must not contain null bytes|$said" || failed=1
check "a start and a thread take the bytecode, and the text of a function is the source's" "$said true
$said true" "$(timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$work/bytecode.wasm" /ask.js 2>&1)"
check "the sidecar runtime takes it" "$("$ROOT/scripts/run.sh" "$BARE" --linked 2>&1)" "$(timeout 60 "$ROOT/scripts/run.sh" "$work/bytecode.wasm" --listed 2>&1)"
node "$work/change.mjs" "$BARE" "$work/text.wasm" 'text|--linked|--listed' || failed=1
check "another text is compiled" "$("$ROOT/scripts/run.sh" "$BARE" --linked 2>&1)" "$(timeout 60 "$ROOT/scripts/run.sh" "$work/text.wasm" --listed 2>&1)"

objects=$(dirname "$(find "$B/_deps" -name quickjs.c.o)"); mkdir "$work/other"
if node "$ROOT/bare/precompile/precompile.mjs" "$S" "$work/other" "$S/bare/src/bare.js.h" "$B/runtime.bundle.h" "$objects/cutils.c.o" > "$work/said" 2>&1; then failed=1; echo "another engine: not refused"
else grep -q 'not of the engine in the program' "$work/said" && echo "another engine: the build stops" || { failed=1; cat "$work/said"; }; fi

# The compiler itself, built for the host, on the same scripts and one with every kind of constant.
mkdir "$work/disk"; cp "$B/precompile/scripts/"*.js "$ROOT/tests/bytecode/case.js" "$ROOT/tests/bytecode/constants.js" "$work/disk/"
{ sed 's#\t[^\t]*/scripts/#\t/#' "$B/precompile/scripts.list"; printf 'case\t/case.js\tmodule\nconstants\t/constants.js\tmodule\n'; } > "$work/list"
wasixcc -O1 -I"$S/quickjs" -I"$S/libqjs/src" "$ROOT/bare/precompile/precompile.c" "$ROOT/bare/tags.s" "$objects"/*.o -sMODULE_KIND=static-main -Wl,-z,stack-size=8388608 -o "$work/precompile.wasm" 2> "$work/cc" || { cat "$work/cc"; failed=1; }
timeout 60 "$ROOT/scripts/run.sh" --dir "$work/disk" "$work/precompile.wasm" /precompiled.bin < "$work/list" > "$work/wasm.txt"
sed "s#\t/#\t$work/disk/#" "$work/list" | "$B"/precompile/precompile-* "$work/native.bin" > "$work/native.txt"
if [ -s "$work/native.bin" ] && cmp "$work/native.bin" "$work/disk/precompiled.bin" && cmp "$work/native.txt" "$work/wasm.txt"; then echo "a 32-bit engine: the same $(grep -c ^made "$work/native.txt") scripts, $(stat -c %s "$work/native.bin") bytes"; else failed=1; echo "a 32-bit engine: other bytes"; fi
[ $failed = 0 ] && echo "precompiled: PASS" || echo "precompiled: FAIL"
exit $failed
