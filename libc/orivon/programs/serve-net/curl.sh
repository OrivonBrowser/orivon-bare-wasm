#!/bin/bash
# curl 8.15.0 with OpenSSL and zlib, and its own test suite run with the host's curl.
NAME=curl URL=https://curl.se/download/curl-8.15.0.tar.gz KIND=fork
SUM=d85cfc79dc505ff800cb1d321a320183035011fa08cb301356425d86be8fc53c
. "$(dirname "$0")/lib.sh"
FLAGS="--disable-shared --without-libpsl --without-brotli --without-zstd --without-nghttp2 --without-libidn2 --disable-ldap --disable-docs"
linux () { auto_linux $FLAGS --with-openssl; }
host () { auto_host $FLAGS --with-openssl="$WASM_DEPS" --with-zlib="$WASM_DEPS"; }
# CURL_CASES picks them (all of 1 to 500 by default): what the client does over HTTP, FTP and the mail protocols.
cases () { echo "${CURL_CASES:-1 to 500}"; }
test_linux () { cd "$CACHE/$NAME/linux" && make -j "$JOBS" -C tests && cd tests && timeout -k 5 1500 perl ./runtests.pl -a -s -j4 $(cases) '!flaky'; }
# The suite's servers are this computer's; the curl it starts is the host's. The servers are built by the Linux half.
before_test_host () { mirrored; }
test_host () {
  local dir=$CACHE/$NAME/host; cd "$dir" || return
  bash "$HERE/as-linux.sh" "$CACHE/$NAME/mirror" src/curl && cd "$CACHE/$NAME/linux/tests" &&
    timeout -k 5 1700 perl ./runtests.pl -n -a -s -j4 ${CURL_FLAGS:-} -c "$dir/src/curl" $(cases) '!flaky'
}
recipe "$@"
