#!/bin/bash
# M4: a Corestore is written, closed and opened again, in two runs of bare.wasm on one folder, with no stand-in running; a second
# Corestore on the folder is refused while the first is open. Needs scripts/env.sh's node, npm, and SHIM, as scripts/run.sh does.
#   BARE         another program to try (dist/bare.wasm)
#   IN=native    in BARE_NATIVE, a native bare: runs the same on this computer instead, with the published prebuilds
#   BLOCKS       how many blocks are written (2000)
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}; BLOCKS=${BLOCKS:-2000}
cache=$ROOT/build/m4; work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
# The add-ons are the ones linked in, and answer only packages of their versions.
. "$ROOT/tests/program.sh"; runs_in "$BARE"
mkdir -p "$cache"
if [ "$(node "$ROOT/tests/pin-linked.mjs" "$cache" corestore@7.16.1 hypercore-storage@3.6.0 {rocksdb-native,sodium-native,quickbit-native,simdle-native,fs-native-extensions,bare-fs,bare-os,bare-path}@linked)" != same ] || [ ! -e "$cache/.done" ]; then
  rm -rf "$cache/.done" "$cache/node_modules" "$cache/package-lock.json"
  (cd "$cache" && npm i --no-audit --no-fund --ignore-scripts > npm.log 2>&1) || { tail -5 "$cache/npm.log"; echo "m4-corestore: FAIL in $RAN"; exit 1; }
  touch "$cache/.done"
fi
node "$ROOT/tests/pin-linked.mjs" --check "$cache" || { echo "m4-corestore: FAIL in $RAN"; exit 1; }
cp -r "$cache/node_modules" "$work/"
cat > "$work/lib.js" <<'JS'
exports.block = (core, i) => Buffer.from(`${core} block ${i} `.repeat(1 + (i % 7) * (i % 100 === 0 ? 400 : 1)))
exports.check = (ok, what) => { if (!ok) throw new Error('wrong: ' + what) }
JS
cat > "$work/write.js" <<'JS'
const Corestore = require('corestore')
const { block, check } = require('./lib')
const blocks = Number(Bare.argv[2])
async function main () {
  const store = new Corestore('./store')
  await store.ready()
  const keys = []
  for (const name of ['one', 'two', 'three']) {
    const core = store.get({ name })
    await core.ready()
    for (let i = 0; i < blocks; i += 100) {
      await core.append(Array.from({ length: Math.min(100, blocks - i) }, (_, k) => block(name, i + k)))
    }
    check(core.length === blocks, 'length')
    keys.push(core.key.toString('hex') + ' ' + (await core.treeHash()).toString('hex'))
  }
  // Two owners of one folder would destroy it.
  let refused = false
  const second = new Corestore('./store')
  try { await second.ready() } catch { refused = true }
  check(refused, 'a second Corestore opened the same folder')
  await store.close()
  console.log(keys.join('\n'))
}
main()
JS
cat > "$work/read.js" <<'JS'
const Corestore = require('corestore')
const { block, check } = require('./lib')
const blocks = Number(Bare.argv[2])
async function main () {
  const store = new Corestore('./store')
  await store.ready()
  const keys = []
  for (const name of ['one', 'two', 'three']) {
    const core = store.get({ name })
    await core.ready()
    check(core.length === blocks, 'length ' + core.length)
    for (let i = 0; i < blocks; i++) check((await core.get(i, { wait: false })).equals(block(name, i)), name + ' ' + i)
    keys.push(core.key.toString('hex') + ' ' + (await core.treeHash()).toString('hex'))
    // It goes on from where it was.
    await core.append('more')
    check(core.length === blocks + 1, 'append after a reopen')
    await core.truncate(blocks)
  }
  await store.close()
  console.log(keys.join('\n'))
}
main()
JS
run () {
  if [ -n "${BARE_NATIVE:-}" ]; then (cd "$work" && timeout 120 "$BARE_NATIVE" "$1.js" "$BLOCKS")
  else : | timeout 120 "$ROOT/scripts/run.sh" --dir "$work" "$BARE" "/$1.js" "$BLOCKS"; fi > "$work/$1.out" 2> "$work/$1.err"
}
red () { echo "$*"; tail -20 "$work"/*.err; echo "m4-corestore: FAIL in $RAN"; exit 1; }
t=$(date +%s%N)
run write || red "write: status $?"
echo "written in $((($(date +%s%N) - t) / 1000000)) ms"; t=$(date +%s%N)
run read || red "read: status $?"
echo "read in $((($(date +%s%N) - t) / 1000000)) ms"
[ -s "$work/write.out" ] && cmp "$work/write.out" "$work/read.out" || red "the keys or hashes differ"
! grep -h 'STAND-IN' "$work"/*.err "$work"/*.out || red "a stand-in ran"
echo "m4-corestore: PASS in $RAN"
