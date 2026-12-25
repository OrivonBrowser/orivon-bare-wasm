#!/bin/bash
# nginx 1.28 with its stream and mail modules as .so files and several worker processes, judged by nginx's own test files,
# run by this computer's prove against nginx on Linux and on the host. Its configure runs each check on the host (../lang/wcc).
# No source file is changed.
#
#   bash libc/orivon/programs/forkpic/nginx.sh [fetch] [linux] [host] [test-linux] [test-host]
#
# NGINX_TESTS names test files of nginx-tests; NGINX_WORKERS the worker processes (3).
. "$(dirname "$0")/lib.sh"
NAME=nginx-so
URL=https://codeload.github.com/nginx/nginx/tar.gz/refs/tags/release-1.28.0
SUM=c6e2d307b6ba41080136bbea1ebf0cb6836e20e06655d0550e31ad070bc5eecd
TESTS=${NGINX_TESTS:-"http_*.t index.t autoindex.t auth_basic.t auth_request*.t map*.t rewrite*.t proxy.t proxy_keepalive.t proxy_chunked.t limit_conn.t limit_req.t gzip*.t ssi.t sub_filter.t range*.t upstream*.t access_log.t error_log.t config_dump.t stream_*.t mail_*.t worker_shutdown_timeout*.t binary_upgrade.t"}
TESTS_URL=https://codeload.github.com/nginx/nginx-tests/tar.gz/a4a6bbd1163ea0dc833ef5d22dcbe635c505833b
PCRE_URL=https://codeload.github.com/PCRE2Project/pcre2/tar.gz/refs/tags/pcre2-10.44
OPTS="--with-stream=dynamic --with-mail=dynamic --without-http_gzip_module --http-client-body-temp-path=client_body_temp --http-proxy-temp-path=proxy_temp"
OPTS="$OPTS --http-fastcgi-temp-path=fastcgi_temp --http-uwsgi-temp-path=uwsgi_temp --http-scgi-temp-path=scgi_temp"

fetch_all () {
  fetch && get nginx-tests $TESTS_URL cf186ca45e81b4af707b1ad8c37e6cc5de72ff735cf49049b1d49fb05e946006 &&
    get pcre2 $PCRE_URL 07a002e8216382a96f722bc4a831f3d77457fe3e9e62a6dff250a2dd0e9c5e6d
}

# pcre <folder to install in> <configure arguments>...
pcre () {
  local to=$1; shift
  [ -f "$to/lib/libpcre2-8.a" ] && return 0
  tree pcre2 "$to-build" && (cd "$to-build" && ./autogen.sh && ./configure --prefix="$to" --disable-shared --with-pic "$@" && make -j"$JOBS" libpcre2-8.la && make install-libLTLIBRARIES install-includeHEADERS install-nodist_includeHEADERS)
}
linux () {
  unpack linux && cd "$CACHE/$NAME/linux" && ./auto/configure $OPTS && make -j"$JOBS"
}
host () {
  unpack host || return 1
  ( wasm_env; local deps=$CACHE/$NAME/deps
    pcre "$deps" --host=wasm32-unknown-linux-musl --build="$(cc -dumpmachine)" || exit 1
    export WCC_ROOT=$CACHE/$NAME/host SHIM; cd "$WCC_ROOT" || exit 1
    [ -f objs/Makefile ] || ./auto/configure --crossbuild=Linux:6.6.0:wasm32 --with-cc="$HERE/../lang/wcc" --with-cc-opt="-O2 -I$deps/include" \
      --with-ld-opt="-L$deps/lib" $OPTS || exit 1
    make -j"$JOBS" )
}
# Test files are given as names or patterns of the suite's folder.
run () { # run <binary for the tests> <modules folder> <results>
  local t=$CACHE/$NAME/suite n
  [ -d "$t" ] || { tree nginx-tests "$t" || return 1; }
  local tmp=${TESTS_TMP:-$CACHE/$NAME/tmp}; mkdir -p "$tmp"; : > "$3"
  (cd "$t" && for n in $TESTS; do ls $n 2> /dev/null; done) | sort -u | while read -r n; do
    local out; out=$(cd "$t" && env -i PATH=/usr/bin:/bin HOME=/tmp TMPDIR="$tmp" LANG=C TEST_NGINX_BINARY="$1" TEST_NGINX_MODULES="$2" \
      TEST_NGINX_GLOBALS="worker_processes ${NGINX_WORKERS:-3};" timeout -k 5 200 prove -v "$n" < /dev/null 2>&1)
    echo "$n $(grep -cE '^ok ' <<< "$out") ok, $(grep -cE '^not ok ' <<< "$out") not ok, $(grep -E '^Result: ' <<< "$out" | cut -d' ' -f2)" >> "$3"
    printf '%s\n' "$out" > "$CACHE/$NAME/log/$n.${3##*.}"
    pkill -9 -f "$tmp|nginx-on-host" 2> /dev/null
  done
  cat "$3"
}
test_linux () { run "$CACHE/$NAME/linux/objs/nginx" "$CACHE/$NAME/linux/objs" "$CACHE/$NAME/log/results.linux"; }

# The program the tests start: nginx on the host. The tests write the paths of their own temporary folders into the
# configuration, so TMPDIR lies in the folder the host shows as "/", and a link there leads its own full path back to it.
test_host () {
  local root=$CACHE/$NAME/root start=$CACHE/$NAME/nginx-on-host
  rm -rf "$root"; mkdir -p "$root/tmp" "$root/modules" "$root$(dirname "$root")"; shell "$root"
  ln -s "$(realpath -m --relative-to="$root$(dirname "$root")" "$root")" "$root$root"
  cp "$CACHE/$NAME/host/objs/"*.so "$root/modules/"
  cat > "$start" <<END
#!/bin/sh
exec "$(command -v node)" --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$root" --cwd /tmp --env PATH=/usr/bin:/bin --argv0 nginx "$CACHE/$NAME/host/objs/nginx.wasm" "\$@"
END
  chmod +x "$start"
  export TMPDIR_ROOT=$root; TESTS_TMP=$root/tmp run "$start" /modules "$CACHE/$NAME/log/results.host"
  diff "$CACHE/$NAME/log/results.linux" "$CACHE/$NAME/log/results.host"; echo "diff $?"
}
[ $# = 0 ] && set -- fetch_all linux host test-linux test-host
for step; do case $step in fetch|fetch_all) fetch_all || exit 1 ;; *) recipe "$step" || exit 1 ;; esac; done
