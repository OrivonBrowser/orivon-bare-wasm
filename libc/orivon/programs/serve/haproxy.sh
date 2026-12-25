#!/bin/bash
# HAProxy 3.2.4 proxying HTTP, built for its plainest target.
# It notes its callers for its own diagnostics, which this compiler cannot tell: compat/return-address.h answers none.
NAME=haproxy URL=https://www.haproxy.org/download/3.2/src/haproxy-3.2.4.tar.gz KIND=fork
SUM=5d4b2ee6fe56b8098ebb9c91a899d728f87d64cd7be8804d2ddcc5f937498c1d
. "$(dirname "$0")/../serve-net/lib.sh"
linux () { unpack linux && make -C "$CACHE/$NAME/linux" -j "$JOBS" TARGET=generic; }
host () { unpack host && wasm_env && BW_SYSROOTS_INCLUDE=$ROOT/build/sysroots/sysroot/include && make -C "$CACHE/$NAME/host" -k -j "$JOBS" TARGET=generic CC="$CC" LD="$CC" DEFINE="-include $BW_SYSROOTS_INCLUDE/compat/return-address.h"; }
# Used as a proxy: a frontend hands requests to two backends served by the same process, round robin, over kept connections.
# It calls functions through pointers of other types, so the host is told to let it.
use () {
  local t=$CACHE/$NAME/$SIDE/use port=$1 url; url=http://127.0.0.1:$1
  rm -rf "$t" && mkdir -p "$t" && cd "$t" || return
  cat > haproxy.cfg <<EOC
global
  maxconn 200
defaults
  mode http
  timeout connect 20s
  timeout client 60s
  timeout server 60s
frontend front
  bind 127.0.0.1:$port
  http-response add-header X-Proxy haproxy
  acl deny_me path /forbidden
  http-request deny if deny_me
  default_backend pool
backend pool
  balance roundrobin
  server one 127.0.0.1:$((port + 1))
  server two 127.0.0.1:$((port + 2))
frontend one
  bind 127.0.0.1:$((port + 1))
  http-request return status 200 content-type text/plain lf-string "one %[path]\n"
frontend two
  bind 127.0.0.1:$((port + 2))
  http-request return status 200 content-type text/plain lf-string "two %[path]\n"
EOC
  if [ $SIDE = linux ]; then "$CACHE/$NAME/linux/haproxy" -db -f haproxy.cfg > proxy.log 2>&1 &
  else wasm 300 "$t" --env ORIVON_CALL_CASTS=1 "$CACHE/$NAME/host/haproxy" -db -f haproxy.cfg > proxy.log 2>&1 & fi
  local server=$!
  listening tcp "$port" && listening tcp $((port + 1)) && listening tcp $((port + 2)) && {
    check "a request reaches a backend" bash -c "curl -sS -m 30 $url/a | grep -qE '^(one|two) /a'"
    check "round robin over both" bash -c "[ \$(for i in 1 2 3 4; do curl -sS -m 30 $url/r; done | cut -d' ' -f1 | sort | uniq -c | grep -c ' 2 ') = 2 ]"
    check "a header added to the answer" bash -c "curl -sS -m 30 -D - -o /dev/null $url/h | grep -qi '^x-proxy: haproxy'"
    check "a rule that refuses" bash -c "[ \$(curl -s -m 30 -o /dev/null -w '%{http_code}' $url/forbidden) = 403 ]"
    check "two requests over one connection" bash -c "curl -sS -m 30 -v $url/x $url/y 2>&1 | grep -qi 're-using\|reusing'"
    check "forty requests, eight at once" bash -c "[ \$(seq 40 | xargs -P8 -I{} curl -sS -m 60 $url/{} | grep -c .) = 40 ]"
  }
  kill $server 2> /dev/null; wait $server 2> /dev/null
  checked || { tail -20 proxy.log; return 1; }
}
test_linux () { SIDE=linux use 15801; }
test_host () { SIDE=host use 15811; }
recipe "$@"
