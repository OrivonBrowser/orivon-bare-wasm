#!/bin/bash
# iperf 3.19.1: transfers between its own server and client, TCP and UDP.
NAME=iperf3 URL=https://github.com/esnet/iperf/releases/download/3.19.1/iperf-3.19.1.tar.gz KIND=fork
SUM=dc63f89ec581ea99f8b558d8eb35109de06383010db5a1906c208a562ba0c270
. "$(dirname "$0")/lib.sh"
linux () { auto_linux --disable-shared --without-openssl; }
host () { auto_host --disable-shared --without-openssl; }
moved () { python3 -c 'import json,sys; r = json.load(open(sys.argv[1])); e = r["end"]; assert "error" not in r, r; assert (e.get("sum_received") or e["sum"])["bytes"] > 0' "$1"; }
transfer () {
  local out=$1 port=$2; shift 2
  ./src/iperf3 -s -1 -p "$port" > server.log 2>&1 & local server=$!
  listening tcp "$port" && timeout -k 5 60 ./src/iperf3 -c 127.0.0.1 -p "$port" -t 3 -J "$@" > "$out"
  local status=$?; [ $status = 0 ] || { kill $server 2> /dev/null; cat "$out" server.log; }
  wait $server; [ $status = 0 ] && moved "$out"
}
run_tests () {
  local dir=$CACHE/$NAME/$SIDE port=$1
  wrapped "$dir" src/iperf3 || return
  # A stream's buffer is a file of TMPDIR, which has to be inside the folder the program sees.
  cd "$dir" && mkdir -p tmp && export TMPDIR=$dir/tmp || return
  check "TCP" transfer tcp.json "$port"
  check "TCP, the server sends" transfer r.json "$((port + 1))" -R
  check "four streams" transfer p.json "$((port + 2))" -P 4
  check "both ways at once" transfer b.json "$((port + 3))" --bidir
  check "UDP at 20 Mbit/s" transfer u.json "$((port + 4))" -u -b 20M
  checked
}
test_linux () { SIDE=linux run_tests 15401; }
test_host () { SIDE=host run_tests 15421; }
recipe "$@"
