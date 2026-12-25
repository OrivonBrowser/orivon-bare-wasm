#!/bin/bash
# GNU wget 1.25.0, fetching over HTTP and HTTPS.
NAME=wget URL=https://ftpmirror.gnu.org/wget/wget-1.25.0.tar.gz KIND=fork
SUM=766e48423e79359ea31e41db9e5c289675947a7fcf2efdcedb726ac9d0da3784
. "$(dirname "$0")/lib.sh"
FLAGS="--without-libpsl --disable-iri --disable-pcre --disable-pcre2 --without-libuuid --disable-nls --with-ssl=openssl"
linux () { auto_linux $FLAGS; }
host () { auto_host $FLAGS --with-libssl-prefix="$WASM_DEPS" CPPFLAGS="-I$WASM_DEPS/include" LDFLAGS="-L$WASM_DEPS/lib"; }
# Its two suites, each case against a server of this computer's: testenv (Python, HTTP and HTTPS) and tests (Perl).
suites () { local status=0; make -C testenv -k -j4 check || status=1; make -C tests -k -j4 check || status=1; return $status; }
test_linux () { cd "$CACHE/$NAME/linux" && suites; }
test_host () {
  local dir=$CACHE/$NAME/host; cd "$dir" || return
  wasm_env && linked "$dir" && bash "$HERE/as-linux.sh" "$dir" src/wget && suites
}
recipe "$@"
