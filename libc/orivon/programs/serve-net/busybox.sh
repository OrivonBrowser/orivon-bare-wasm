#!/bin/bash
# BusyBox 1.36.1 cut down to its web server: httpd with CGI, authentication, ranges and MIME types.
# The default configuration is another recipe's matter (GAPS).
NAME=busybox URL=https://busybox.net/downloads/busybox-1.36.1.tar.bz2 KIND=fork
SUM=b8cc24c9574d809e7279c3be349795c5d5ceb6fdf19ca709f80cde50e47de314
. "$(dirname "$0")/lib.sh"
# Every option of networking/httpd.c.
configure_httpd () {
  make allnoconfig HOSTCC=cc > /dev/null || return
  local o
  for o in HTTPD HTTPD_PORT_DEFAULT_80 HTTPD_RANGES HTTPD_SETUID HTTPD_BASIC_AUTH HTTPD_AUTH_MD5 HTTPD_CGI HTTPD_CONFIG_WITH_SCRIPT_INTERPRETER \
    HTTPD_SET_REMOTE_PORT_TO_ENV HTTPD_ENCODE_URL_STR HTTPD_ERROR_PAGES HTTPD_PROXY HTTPD_GZIP HTTPD_ETAG HTTPD_LAST_MODIFIED HTTPD_DATE HTTPD_ACL_IP LFS; do
    sed -i "s/^# CONFIG_FEATURE_$o is not set/CONFIG_FEATURE_$o=y/; s/^# CONFIG_$o is not set/CONFIG_$o=y/" .config
  done
  yes "" | make oldconfig HOSTCC=cc > /dev/null
}
linux () { unpack linux && cd "$CACHE/$NAME/linux" && configure_httpd && make -j "$JOBS"; }
# No IPv6: in6_addr has no s6_addr32 yet (GAPS). mode_string.c gets Linux's file type bits (GAPS).
host () { unpack host && wasm_env && cd "$CACHE/$NAME/host" && configure_httpd && make -k -j "$JOBS" CC="$NET/gaps/cc-groups.sh" AR="$AR" HOSTCC=cc SKIP_STRIP=y CFLAGS_mode_string.o="-include $NET/gaps/mode.h"; }
says () { local want=$1; shift; curl -s -m 30 -i "$@" | tr -d '\r' > got; grep -q "$want" got || { head -20 got; return 1; }; }
run_tests () {
  local dir=$CACHE/$NAME/$SIDE port=$1 url=http://127.0.0.1:$1
  wrapped "$dir" busybox || return
  rm -rf "$dir/www" && mkdir -p "$dir/www/cgi-bin" "$dir/www/private" && cd "$dir" || return
  echo "<p>front</p>" > www/index.html; echo "kept" > www/private/page; seq 1 200000 > www/big.txt; gzip -k www/big.txt
  printf '#!/bin/sh\necho "Content-Type: text/plain"\necho\necho "method $REQUEST_METHOD query $QUERY_STRING"\n[ "$REQUEST_METHOD" = POST ] && echo "body $(head -c "$CONTENT_LENGTH")"\n' > www/cgi-bin/say
  chmod +x www/cgi-bin/say
  printf '/private:me:secret\n.xyz:application/x-xyz\n' > httpd.conf; echo x > www/a.xyz
  ./busybox httpd -f -vv -p 127.0.0.1:"$port" -h www -c "$dir/httpd.conf" > httpd.log 2>&1 & local server=$!
  listening tcp "$port" && {
    check "the index page" says "<p>front</p>" "$url/"
    check "a large file whole" bash -c "curl -s -m 60 $url/big.txt | cmp - www/big.txt"
    check "a range of it" says "206 Partial" -r 100-199 "$url/big.txt"
    check "HEAD" says "Content-Length: 13" -I "$url/index.html"
    check "no such page" says "404 Not Found" "$url/none"
    check "a password asked" says "401 Unauthorized" "$url/private/page"
    check "a password taken" says "^kept" -u me:secret "$url/private/page"
    check "a type of its configuration" says "application/x-xyz" "$url/a.xyz"
    check "a CGI program" says "method GET query a=1" "$url/cgi-bin/say?a=1"
    check "a CGI program posted to" says "body hello" -d hello "$url/cgi-bin/say"
    check "not changed" says "304 Not Modified" -H "If-None-Match: $(curl -sI -m 30 $url/index.html | tr -d '\r' | sed -n 's/^ETag: //p')" "$url/index.html"
    check "a gzipped file beside" says "Content-Encoding: gzip" -H "Accept-Encoding: gzip" "$url/big.txt"
    check "twelve at once" bash -c "seq 12 | xargs -P 12 -I{} sh -c 'curl -s -m 90 $url/big.txt | cmp - www/big.txt'"
  }
  kill $server 2> /dev/null; wait
  checked || { tail -5 httpd.log; return 1; }
}
test_linux () { SIDE=linux run_tests 15501; }
test_host () { SIDE=host run_tests 15511; }
recipe "$@"
