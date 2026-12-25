#!/bin/bash
# Two peers, each behind a NAT router of its own, find each other through a private DHT and punch a hole, all in Linux network
# namespaces on this computer: no root, no container, nothing leaves it, and everything ends with the script. A writes (it announces
# the topic), B reads (it looks the topic up and starts the connection). Needs unshare, ip, iptables, npm, and SHIM as scripts/run.sh does.
#   BARE         the program (dist/bare.wasm); a linked.json beside it pins the add-ons the test installs
#   BARE_NATIVE  a native bare, for a side that is native
#   SIDE_A, SIDE_B       wasm (default), native, or alternate (native on the odd joins, wasm on the even ones)
#   ROUTER_A, ROUTER_B   easy (keeps the port, default) or hard (another random port for every destination)
#   JOINS        how many joins (1), each with two new processes
#   LIMIT        seconds the reader has to connect after it asks (60)
#   DELAY        milliseconds each router adds to what it sends out (15); none where the kernel has no netem
#   MIN          how many joins of each pair of kinds must connect (all, when neither router is hard; else 1)
#   TRACE=1      what hyperdht's punching did, in the logs
#   LOGS         a folder the logs are kept in
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
SIDE_A=${SIDE_A:-wasm}; SIDE_B=${SIDE_B:-wasm}; ROUTER_A=${ROUTER_A:-easy}; ROUTER_B=${ROUTER_B:-easy}
JOINS=${JOINS:-1}; LIMIT=${LIMIT:-60}; DELAY=${DELAY:-15}
hosts=11.0.0.1; bootstrap=$hosts:49737

kind () { if [ "$1" = alternate ]; then [ $(($2 % 2)) = 1 ] && echo native || echo wasm; else echo "$1"; fi; }
fail () { echo "nat-lab: $*"; echo "nat-lab: FAIL"; exit 1; }

if [ "${1:-}" != --inside ]; then
  : "${SHIM:?SHIM names a checkout of orivon-shim}"
  case "$SIDE_A$SIDE_B" in *native*|*alternate*) : "${BARE_NATIVE:?BARE_NATIVE names a native bare}" ;; esac
  [ -e "$BARE" ] || fail "no program at $BARE"
  cache=${CACHE:-$ROOT/build/nat-lab}; mkdir -p "$cache"
  linked=$(dirname "$BARE")/linked.json
  node -e '
    const fs = require("fs"); const [file, linked] = process.argv.slice(1)
    const overrides = fs.existsSync(linked) ? Object.fromEntries(JSON.parse(fs.readFileSync(linked)).linked.map((x) => [x.slice(0, x.lastIndexOf("@")).replace("__", "/"), x.slice(x.lastIndexOf("@") + 1)])) : {}
    const want = JSON.stringify({ private: true, dependencies: { b4a: "1.9.1", "hypercore-crypto": "3.7.0", hyperdht: "6.37.0", hyperswarm: "4.17.2" }, overrides })
    if (!fs.existsSync(file) || fs.readFileSync(file, "utf8") !== want) { fs.writeFileSync(file, want); fs.rmSync(file.replace("package.json", ".done"), { force: true }) }
  ' "$cache/package.json" "$linked" || fail "package.json"
  if [ ! -e "$cache/.done" ]; then
    (cd "$cache" && npm i --no-audit --no-fund --ignore-scripts > npm.log 2>&1) || { tail -n 5 "$cache/npm.log"; fail "npm"; }
    touch "$cache/.done"
  fi
  work=$(mktemp -d); trap 'rm -rf "${work:?}"' EXIT
  node "$ROOT/tests/nat-lab-run.mjs" --build "$work/host" || fail "the host does not build"
  for side in a b; do mkdir -p "$work/$side/app"; cp -r "$cache/node_modules" "$work/$side/app/"; cp "$ROOT/tests/nat-lab-peer.js" "$work/$side/app/peer.js"; done
  cat > "$work/dht.cjs" <<'JS'
const DHT = require(process.argv[2])
const host = process.argv[3]
;(async () => {
  for (let port = 49737; port <= 49741; port++) await DHT.bootstrapper(port, host, port === 49737 ? {} : { bootstrap: [{ host, port: 49737 }] }).fullyBootstrapped()
  console.log('dht up')
})()
JS
  export BARE CACHE="$cache" SIDE_A SIDE_B ROUTER_A ROUTER_B JOINS LIMIT DELAY
  # A pid namespace of its own: whatever is still running ends when this script does.
  unshare --user --map-root-user --net --mount --pid --fork --kill-child --mount-proc bash "$0" --inside "$work"
  status=$?
  [ -n "${LOGS:-}" ] && mkdir -p "$LOGS" && cp "$work"/*.log "$LOGS"/ 2> /dev/null
  exit $status
fi

work=$2
mount -t tmpfs tmpfs /run && ip link set lo up && ip link add br0 type bridge && ip addr add $hosts/24 dev br0 && ip link set br0 up || fail "no namespaces here"
# network <side> <number> <router>: the router's namespace r<side> and the peer's p<side> behind it.
network () {
  local s=$1 n=$2 random=; [ "$3" = hard ] && random=--random-fully
  ip netns add r$s && ip netns add p$s || return
  ip link add w$s type veth peer name wan netns r$s && ip link set w$s master br0 up || return
  ip link add lan netns r$s type veth peer name eth0 netns p$s || return
  ip -n r$s addr add 11.0.0.$((n + 1))/24 dev wan && ip -n r$s link set wan up && ip -n r$s link set lo up || return
  ip -n r$s addr add 10.$n.0.1/24 dev lan && ip -n r$s link set lan up || return
  ip -n p$s addr add 10.$n.0.2/24 dev eth0 && ip -n p$s link set eth0 up && ip -n p$s link set lo up && ip -n p$s route add default via 10.$n.0.1 || return
  ip netns exec r$s sh -c "sysctl -qw net.ipv4.ip_forward=1 &&
    iptables -t nat -A POSTROUTING -o wan -j MASQUERADE $random &&
    iptables -A INPUT -i wan -j DROP &&
    iptables -A FORWARD -i wan -m conntrack ! --ctstate ESTABLISHED,RELATED -j DROP" || return
  ip netns exec r$s tc qdisc add dev wan root netem delay ${DELAY}ms 2> /dev/null || echo "nat-lab: no netem, no added delay"
}
network a 1 "$ROUTER_A" && network b 2 "$ROUTER_B" || fail "the network does not stand"
node "$work/dht.cjs" "$CACHE/node_modules/hyperdht" $hosts > "$work/dht.log" 2>&1 &
wait_for () { local n; for n in $(seq $(($3 * 5))); do grep -q "$1" "$2" 2> /dev/null && return 0; sleep 0.2; done; return 1; }
wait_for '^dht up' "$work/dht.log" 30 || fail "the private DHT did not start: $(tail -n 3 "$work/dht.log")"

trace=; [ "${TRACE:-}" = 1 ] && trace=trace
# peer <side> <kind> <role> <topic> <log>
peer () {
  if [ "$2" = native ]; then ip netns exec p$1 timeout 400 "$BARE_NATIVE" "$work/$1/app/peer.js" "$3" $bootstrap "$4" $trace > "$5" 2>&1 &
  else ip netns exec p$1 timeout 400 node --experimental-wasm-exnref "$ROOT/tests/nat-lab-run.mjs" "$work/host" "$work/$1" "$BARE" /app/peer.js "$3" $bootstrap "$4" $trace > "$5" 2>&1 & fi
}
sockets () { ip netns exec p$1 sh -c 'while :; do wc -l < /proc/net/udp; sleep 0.2; done' > "$2" 2> /dev/null & }
most () { sort -rn "$1" | awk 'NR == 1 { print $1 - 1 }'; }

declare -A tried made times
for i in $(seq "$JOINS"); do
  a=$(kind "$SIDE_A" "$i"); b=$(kind "$SIDE_B" "$i"); pair="A=$a B=$b"; log=$work/join$i
  peer a "$a" writer join-$i-$$ "$log-a.log"; pa=$!
  wait_for '^joined' "$log-a.log" 150 || fail "join $i: the writer did not announce: $(tail -n 5 "$log-a.log")"
  sockets a "$log-a.sockets.log"; sa=$!; sockets b "$log-b.sockets.log"; sb=$!
  peer b "$b" reader join-$i-$$ "$log-b.log"; pb=$!
  wait_for '^joining' "$log-b.log" 150 || fail "join $i: the reader did not start: $(tail -n 5 "$log-b.log")"
  tried[$pair]=$((${tried[$pair]:-0} + 1))
  if wait_for '^connected' "$log-b.log" "$LIMIT" && wait_for '^got' "$log-b.log" 20; then
    ms=$(sed -n 's/^connected .*@//p' "$log-b.log" | head -n 1)
    made[$pair]=$((${made[$pair]:-0} + 1)); times[$pair]="${times[$pair]:-} $ms"; how="connected in $ms ms"
  else how="no connection in $LIMIT s"; fi
  kill $pa $pb $sa $sb 2> /dev/null; wait $pa $pb $sa $sb 2> /dev/null
  echo "join $i  $pair  $how, most UDP sockets A=$(most "$log-a.sockets.log") B=$(most "$log-b.sockets.log")"
done
status=0
min=${MIN:-}
for pair in "${!tried[@]}"; do
  need=$min; [ -z "$need" ] && { if [ "$ROUTER_A$ROUTER_B" = easyeasy ]; then need=${tried[$pair]}; else need=1; fi; }
  echo "A router $ROUTER_A, B router $ROUTER_B, $pair: ${made[$pair]:-0} of ${tried[$pair]} connected, ms:${times[$pair]:- -}"
  [ "${made[$pair]:-0}" -ge "$need" ] || status=1
done
[ $status = 0 ] && echo "nat-lab: PASS" || echo "nat-lab: FAIL"
exit $status
