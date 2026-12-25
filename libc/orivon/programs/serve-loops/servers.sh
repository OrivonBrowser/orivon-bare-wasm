#!/bin/bash
# One small server on each of the four libraries (servers/*.c), held by 200 clients at once (servers/clients.mjs). Run it
# after the libraries' recipes in ../serve have built them.
#
#   bash libc/orivon/programs/serve-loops/servers.sh
set -u
NAME=servers
. "$(dirname "$0")/../serve/lib.sh"
SRC=$ROOT/libc/orivon/programs/serve-loops/servers
# build <side> <compiler and flags...>: every server against that side's libraries.
build () {
  local side=$1; shift
  local out=$CACHE/$NAME/$side lib=$CACHE; mkdir -p "$out"
  "$@" -O1 "$SRC/uv.c" -I"$lib/libuv/$side/include" "$lib/libuv/$side/out/libuv.a" -lpthread -ldl -lrt -o "$out/uv" &&
  "$@" -O1 "$SRC/ev.c" -I"$lib/libev/$side" "$lib/libev/$side/out/.libs/libev.a" -lpthread -lm -o "$out/ev" &&
  "$@" -O1 "$SRC/event.c" -I"$lib/libevent/$side/include" -I"$lib/libevent/$side/out/include" "$lib/libevent/$side/out/.libs/libevent.a" "$lib/libevent/$side/out/.libs/libevent_pthreads.a" -lpthread -o "$out/event" &&
  "$@" -O1 -DCARES_STATICLIB "$SRC/ares.c" -I"$lib/c-ares/$side/include" -I"$lib/c-ares/$side/out" "$lib/c-ares/$side/out/lib/libcares.a" -lpthread -o "$out/ares"
}
linux () { build linux cc; }
host () { KIND=fork; wasm_env && build host wasixcc; }
# held <echo|http> <command...>: starts the server, holds it with the clients, and prints what it said.
held () {
  local kind=$1 log; shift
  log=$(mktemp)
  "$@" > "$log" 2>&1 &
  local server=$! port=
  for _ in $(seq 200); do port=$(sed -n 's/^listening //p' "$log"); [ -n "$port" ] && break; sleep 0.05; done
  [ -n "$port" ] || { cat "$log"; return 1; }
  timeout -k 5 90 node "$SRC/clients.mjs" "$kind" "$port"
  wait "$server"; local status=$?
  grep -v '^listening' "$log"; rm -f "$log"; return $status
}
all () {
  local out=$CACHE/$NAME/$1 status=0; shift
  for name in uv ev; do echo "== $name"; held echo "$@" "$out/$name" || status=1; done
  echo "== event"; held http "$@" "$out/event" || status=1
  echo "== ares"; "$@" "$out/ares" || status=1
  return $status
}
on_host () { local program=$1; wasm 120 "$CACHE/$NAME/root" "$program"; }
test_linux () { all linux timeout -k 5 120; }
test_host () { mkdir -p "$CACHE/$NAME/root/tmp" && all host on_host; }
[ $# != 0 ] || set -- linux host test-linux test-host
recipe "$@"
