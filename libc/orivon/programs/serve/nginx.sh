#!/bin/bash
# nginx 1.30.4 with PCRE2 10.46, zlib (zlib.sh) and OpenSSL (openssl.sh), and the nginx-tests suite against it.
NAME=nginx KIND=fork
URL=http://archive.ubuntu.com/ubuntu/pool/main/n/nginx/nginx_1.30.4.orig.tar.xz
SUM=c069474bbe03be87917fdcad353c33d1a04e693a66fb74a822e06f5b3552cc21
PCRE_URL=http://archive.ubuntu.com/ubuntu/pool/main/p/pcre2/pcre2_10.46.orig.tar.gz
PCRE_SUM=8d28d7f2c3b970c3a4bf3776bcbb5adfc923183ce74bc8df1ebaad8c1985bd07
TESTS_URL=https://codeload.github.com/nginx/nginx-tests/tar.gz/a4a6bbd1163ea0dc833ef5d22dcbe635c505833b
TESTS_SUM=cf186ca45e81b4af707b1ad8c37e6cc5de72ff735cf49049b1d49fb05e946006
. "$(dirname "$0")/../serve-net/lib.sh"
OPTIONS="--with-http_ssl_module --with-http_v2_module --with-http_realip_module --with-http_addition_module --with-http_sub_module \
  --with-http_dav_module --with-http_gzip_static_module --with-http_auth_request_module --with-http_slice_module \
  --with-http_secure_link_module --with-http_random_index_module --with-http_stub_status_module --with-stream --with-stream_ssl_module \
  --with-stream_ssl_preread_module --with-mail --with-mail_ssl_module --with-threads"
get () {
  [ -f "$CACHE/dl/$1" ] || curl -fsSL -o "$CACHE/dl/$1" "$2" || return 1
  echo "$3  $CACHE/dl/$1" | sha256sum -c --status
}
if [ "${1:-fetch}" = fetch ] && [ -z "${IN_SANDBOX:-}" ]; then
  mkdir -p "$CACHE/dl"; get pcre2.tgz "$PCRE_URL" "$PCRE_SUM" && get nginx-tests.tgz "$TESTS_URL" "$TESTS_SUM" || exit 1
fi
linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./configure --prefix="$CACHE/$NAME/linux/prefix" $OPTIONS && make -j "$JOBS"; }
# configure runs the programs it compiles: each is run on the host, so it is told what the host answers.
cc_that_runs () {
  cat > "$CACHE/$NAME/cc" <<'SH'
#!/bin/bash
wasixcc "$@" || exit
out=; while [ $# -gt 0 ]; do [ "$1" = -o ] && out=$2; shift; done
case $out in */autotest)
  mv "$out" "$out.wasm"
  printf '#!/bin/sh\nexec %s --experimental-wasm-exnref %s/scripts/wasix-run.mjs --dir %s %s\n' "$(command -v node)" "$SHIM" "$(cd "$(dirname "$out")" && pwd)" "$(cd "$(dirname "$out")" && pwd)/autotest.wasm" > "$out"
  chmod +x "$out" ;;
esac
SH
  chmod +x "$CACHE/$NAME/cc"
}
pcre () {
  [ -f "$WASM_DEPS/lib/libpcre2-8.a" ] && return 0
  mkdir -p "$CACHE/$NAME/pcre" && tar xf "$CACHE/dl/pcre2.tgz" --strip-components=1 -C "$CACHE/$NAME/pcre" &&
  (wasm_env && cd "$CACHE/$NAME/pcre" && ./configure --host=wasm32-wasi --disable-shared --prefix="$WASM_DEPS" && make -j "$JOBS" && make install)
}
host () {
  unpack host && pcre && cc_that_runs && wasm_env && cd "$CACHE/$NAME/host" &&
  SHIM=$SHIM ./configure --with-cc="$CACHE/$NAME/cc" --prefix="$CACHE/$NAME/host/prefix" $OPTIONS \
    --with-cc-opt="-I$WASM_DEPS/include" --with-ld-opt="-L$WASM_DEPS/lib" && make -j "$JOBS"
}
suite () {
  local dir=$CACHE/$NAME/suite-$1
  rm -rf "$dir"; mkdir -p "$dir/tmp" && tar xf "$CACHE/dl/nginx-tests.tgz" --strip-components=1 -C "$dir" && cd "$dir" || return 1
  # The tests wait five seconds for nginx to be up, which a server that is compiled as it starts does not always manage on
  # a busy computer: they wait thirty, on both sides.
  sed -i 's/for (1 \.\. 50) {/for (1 .. 300) {/' lib/Test/Nginx.pm
  TMPDIR=$dir/tmp TEST_NGINX_BINARY=$CACHE/$NAME/$1/objs/nginx timeout -k 5 "${LIMIT:-5400}" prove -j "${TEST_JOBS:-2}" --timer ${TESTS:-.}
}
test_linux () { suite linux; }
before_test_host () { mirrored; }
test_host () {
  mirrored
  local bin=$CACHE/$NAME/host/objs/nginx
  bash "$HERE/as-linux.sh" "$MIRROR" "$bin" || return 1
  export ORIVON_HOST_PROCESS=1
  suite host
}
recipe "$@"
