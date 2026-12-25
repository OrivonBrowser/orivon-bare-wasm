#!/bin/bash
# M5: two programs that share nothing replicate a Hypercore. One writes it and announces a topic, the other finds it through a private DHT on
# this computer (ten nodes in Node.js: nothing reaches the public network), reads every block and compares the hash. Both store in RocksDB.
# Needs npm, and SHIM as scripts/run.sh does.
#   BARE         another program to try (dist/bare.wasm)
#   READER, WRITER   `native` runs that side in BARE_NATIVE, a native bare, with the published prebuilds: replication between the two kinds
#   BLOCKS       how many blocks of 4 KiB are written (2000)
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}; BLOCKS=${BLOCKS:-2000}
cache=${CACHE:-$ROOT/build/m5}; work=$(mktemp -d); pids=()
trap 'for p in "${pids[@]}"; do kill "$p" 2> /dev/null; done; wait 2> /dev/null; rm -rf "$work"' EXIT
# The add-ons are the ones linked in, and answer only packages of their versions.
. "$ROOT/tests/program.sh"
side_of () { # <native|wasm>: runs_in in a shell of its own, for its line
  if [ "$1" = native ]; then IN=native runs_in ""; else IN=wasix runs_in "$BARE"; fi
}
said="writer $(side_of "${WRITER:-wasm}")
reader $(side_of "${READER:-wasm}")"; echo "$said"
grep -q "^writer runs in .*" <<< "$said" && grep -q "^reader runs in .*" <<< "$said" || { echo "m5-replicate: FAIL"; exit 1; }
RAN=$(sed 's/ runs in \([^,]*\),.*/ in \1/' <<< "$said" | paste -sd, | sed 's/,/, /')
mkdir -p "$cache"
if [ "$(node "$ROOT/tests/pin-linked.mjs" "$cache" corestore@7.16.1 hyperswarm@4.17.2 hyperdht@6 b4a@1)" != same ] || [ ! -e "$cache/.done" ]; then
  rm -rf "$cache/.done" "$cache/node_modules" "$cache/package-lock.json"
  (cd "$cache" && npm i --no-audit --no-fund --ignore-scripts > npm.log 2>&1) || { tail -n 5 "$cache/npm.log"; echo "m5-replicate: FAIL, $RAN"; exit 1; }
  touch "$cache/.done"
fi
node "$ROOT/tests/pin-linked.mjs" --check "$cache" || { echo "m5-replicate: FAIL, $RAN"; exit 1; }
for side in writer reader; do mkdir -p "$work/$side/app"; cp -r "$cache/node_modules" "$work/$side/app/"; done
# Ten nodes, hyperdht's own number. A node reads its NAT from the answers of the nodes it knows and needs three: with three nodes in all it
# can know two, and then gives up the connection that the other side already took for made, which reads here as `length 0`.
cat > "$cache/dht.cjs" <<'JS'
require('hyperdht/testnet')(10, { host: '127.0.0.1' }).then((net) => console.log(net.bootstrap.map(({ host, port }) => `${host}:${port}`).join(',')))
JS
cat > "$work/side.js" <<'JS'
const Corestore = require('corestore')
const Hyperswarm = require('hyperswarm')
const [role, bootstrap, count, key] = Bare.argv.slice(2)
const blocks = Number(count)
const block = (i) => Buffer.alloc(4096, `block ${i} `)
async function main () {
  const store = new Corestore('/app/store')
  await store.ready()
  const swarm = new Hyperswarm({ bootstrap: bootstrap.split(',') })
  swarm.on('connection', (socket) => { socket.on('error', () => {}); store.replicate(socket) })
  if (role === 'writer') {
    const core = store.get({ name: 'shared' })
    await core.ready()
    for (let i = 0; i < blocks; i += 100) await core.append(Array.from({ length: Math.min(100, blocks - i) }, (_, k) => block(i + k)))
    await swarm.join(core.discoveryKey, { server: true, client: false }).flushed()
    console.log('ready', core.key.toString('hex'), (await core.treeHash()).toString('hex'))
    return
  }
  const core = store.get({ key: Buffer.from(key, 'hex') })
  await core.ready()
  const found = store.findingPeers()
  swarm.join(core.discoveryKey, { server: false, client: true })
  swarm.flush().then(found, found)
  await core.update({ wait: true })
  if (core.length !== blocks) throw new Error('length ' + core.length)
  const start = Date.now()
  await core.download({ start: 0, end: blocks }).done()
  const ms = Date.now() - start
  for (let i = 0; i < blocks; i++) if (!(await core.get(i, { wait: false })).equals(block(i))) throw new Error('wrong block ' + i)
  console.log('read', (await core.treeHash()).toString('hex'), Math.round(blocks * 4096 / 1024 / 1024 / (ms / 1000) * 10) / 10 + ' MiB/s')
  await swarm.destroy()
  await store.close()
  Bare.exit(0)
}
main().catch((error) => { console.error(error); Bare.exit(1) })
JS
cp "$work/side.js" "$work/writer/app/"; cp "$work/side.js" "$work/reader/app/"
run () {
  local side=$1 kind=$2; shift 2
  if [ "$kind" = native ]; then sed "s#'/app/store'#'$work/$side/app/store'#" "$work/side.js" > "$work/$side/app/side.js"; exec "$BARE_NATIVE" "$work/$side/app/side.js" "$side" "$@"
  else exec "$ROOT/scripts/run.sh" --dir "$work/$side" "$BARE" /app/side.js "$side" "$@"; fi
}
red () { echo "$*"; tail -n 25 "$work"/*.err; echo "m5-replicate: FAIL, $RAN"; exit 1; }
wait_for () { for _ in $(seq "$3"); do grep -q "$1" "$2" && return 0; sleep 0.5; done; return 1; }
node "$cache/dht.cjs" > "$work/dht.out" 2> "$work/dht.err" & pids+=($!)
wait_for : "$work/dht.out" 40 || red "the private DHT did not start"
bootstrap=$(head -1 "$work/dht.out")
(run writer "${WRITER:-wasm}" "$bootstrap" "$BLOCKS") < <(sleep 600) > "$work/writer.out" 2> "$work/writer.err" & pids+=($!)
wait_for '^ready' "$work/writer.out" 120 || red "the writer is not ready"
read -r _ key hash < <(grep '^ready' "$work/writer.out")
t=$(date +%s%N)
(run reader "${READER:-wasm}" "$bootstrap" "$BLOCKS" "$key") < <(sleep 600) > "$work/reader.out" 2> "$work/reader.err" & reader=$!; pids+=($reader)
( sleep "${LIMIT:-90}"; kill "$reader" ) 2> /dev/null & pids+=($!)
wait "$reader"; status=$?
[ $status = 0 ] || red "reader: status $status"
grep -q "^read $hash " "$work/reader.out" || red "the hashes differ: $(cat "$work/reader.out")"
! grep -h 'STAND-IN' "$work"/*.err "$work"/*.out || red "a stand-in ran"
echo "found, read and compared $BLOCKS blocks in $((($(date +%s%N) - t) / 1000000)) ms, $(cut -d' ' -f3- "$work/reader.out")"
echo "m5-replicate: PASS, $RAN"
