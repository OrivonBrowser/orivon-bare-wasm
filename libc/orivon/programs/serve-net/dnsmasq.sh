#!/bin/bash
# dnsmasq 2.91, answering on a high port as an ordinary user: its own names, a hosts file, forwarding to another of it.
# It takes any system it does not know by its macro for a BSD, so it is told it builds for Linux.
NAME=dnsmasq URL=http://archive.ubuntu.com/ubuntu/pool/main/d/dnsmasq/dnsmasq_2.91.orig.tar.gz KIND=fork
SUM=2d26a048df452b3cfa7ba05efbbcdb19b12fe7a0388761eb5d00938624bd76c8
. "$(dirname "$0")/lib.sh"
linux () { unpack linux && make -C "$CACHE/$NAME/linux" -j "$JOBS"; }
host () { unpack host && wasm_env && make -C "$CACHE/$NAME/host" -k -j "$JOBS" CC="$CC" CFLAGS="-O2"; }
asks () { python3 "$NET/dns-query.py" "$1" "$2" ${4:-} | grep -qx "$3"; }
run_tests () {
  local dir=$CACHE/$NAME/$SIDE port=$1 up=$(($1 + 1)) pids=
  wrapped "$dir" src/dnsmasq || return
  cd "$dir" || return
  echo "10.9.8.7 hosts.example" > hosts.add
  local common="-k -C /dev/null --no-resolv --no-hosts --listen-address=127.0.0.1 --bind-interfaces --pid-file="
  ./src/dnsmasq $common -p "$up" --address=/up.example/10.4.4.4 > up.log 2>&1 & pids=$!
  ./src/dnsmasq $common -p "$port" --address=/fixed.example/10.1.2.3 --addn-hosts="$dir/hosts.add" --server=127.0.0.1#"$up" --log-queries --log-facility=- > main.log 2>&1 & pids="$pids $!"
  listening udp "$port" && listening udp "$up" && {
    check "an address it was given" asks "$port" fixed.example 10.1.2.3
    check "a name of a hosts file" asks "$port" hosts.example 10.9.8.7
    check "forwarded to another server" asks "$port" up.example 10.4.4.4
    check "answered from the cache" asks "$port" up.example 10.4.4.4
    check "asked over TCP" asks "$port" fixed.example 10.1.2.3 tcp
    check "TCP forwarded" asks "$port" other.up.example 10.4.4.4 tcp
    check "a name nothing knows" asks "$port" none.invalid "rcode [235]"
    check "its queries are logged" grep -q "query\[A\] hosts.example" main.log
  }
  kill $pids 2> /dev/null; wait
  checked || { tail -5 main.log; return 1; }
}
test_linux () { SIDE=linux run_tests 15353; }
test_host () { SIDE=host run_tests 15363; }
recipe "$@"
