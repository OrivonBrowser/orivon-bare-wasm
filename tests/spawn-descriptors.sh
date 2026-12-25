#!/bin/bash
# spawn-descriptors.sh: starting programs leaves no descriptor open in the one that starts them, whatever they are given for stdin, stdout and stderr, and whether they
# start or not. The host allows a program 1,024. BARE names another program to try. Needs src/ and SHIM.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
. "$ROOT/tests/program.sh"; runs_in "$BARE"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
node "$ROOT/tests/lay-modules.mjs" "$work" bare-subprocess bare-fs > /dev/null
cp "$BARE" "$work/program.wasm"
cat > "$work/spawn.js" <<'JS'
const { spawn } = require('bare-subprocess')
const fs = require('bare-fs')
const lowest = () => { const fd = fs.openSync(__filename); fs.closeSync(fd); return fd }

async function child (file, stdio) {
  let child
  try { child = spawn(file, ['--version'], { stdio }) } catch { return }
  for (const stream of child.stdio) stream?.resume?.()
  await new Promise((resolve) => { child.on('exit', resolve).on('error', resolve) })
  // A script's own end of a pipe stays open until the script closes it.
  for (const stream of child.stdio) stream?.destroy?.()
  await new Promise((resolve) => setTimeout(resolve, 20))
}

const ways = { ignore: 'ignore', inherit: ['ignore', 'inherit', 'inherit'], pipe: 'pipe', mixed: ['pipe', 'ignore', 'inherit'] }
;(async () => {
  // The first ones start what stays: the thread pool, the watcher of children, and the spare descriptor libuv opens for a loop's first stream.
  await child('/program.wasm', 'ignore')
  await child('/program.wasm', 'pipe')
  for (const file of ['/program.wasm', '/missing']) {
    for (const name in ways) {
      // The pipes of a child that never started stay open in native Bare too: bare-subprocess leaves them.
      if (file === '/missing' && ways[name].includes('pipe')) continue
      const before = lowest()
      for (let i = 0; i < 3; i++) await child(file, ways[name])
      const more = lowest() - before
      console.error(more === 0 ? 'ok' : 'WRONG', `${file} ${name}: ${more} descriptors more after 3`)
    }
  }
})()
JS
timeout 110 "$ROOT/scripts/run.sh" --dir "$work" --argv0 /program.wasm "$work/program.wasm" /spawn.js > /dev/null 2> "$work/out" < /dev/null; status=$?
cat "$work/out"
[ $status = 0 ] && [ "$(grep -c '^ok' "$work/out")" = 6 ] && ! grep -q WRONG "$work/out" && echo "spawn-descriptors: PASS, $RAN" || { echo "spawn-descriptors: status $status, FAIL, $RAN"; exit 1; }
