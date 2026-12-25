#!/bin/bash
# GnuTLS 3.8.3 over GMP 6.3.0 and nettle 3.9.1, and `make check`.
. "$(dirname "$0")/common.sh"
UBUNTU=http://archive.ubuntu.com/ubuntu/pool/main
deps () {
  get $UBUNTU/g/gmp/gmp_6.3.0+dfsg.orig.tar.xz bd2966e6d277f79328e894a5a9f3ba3fbf2ed2be81def5f48623e30c23fb1572 gmp.tar.xz
  get $UBUNTU/n/nettle/nettle_3.9.1.orig.tar.gz ccfeff981b0ca71bbd6fbcb054f407c60ffb644389a5be80d6716d5b550c6ce3 nettle.tar.gz
  get $UBUNTU/g/gnutls28/gnutls28_3.8.3.orig.tar.xz f74fc5954b27d4ec6dfbb11dea987888b5b124289a3703afcada0ee520f4173e gnutls.tar.xz
  lib gmp gmp.tar.xz --disable-assembly &&
  lib nettle nettle.tar.gz --disable-assembler --disable-documentation
}
CONF="--disable-shared --enable-static --disable-cxx --with-included-libtasn1 --with-included-unistring --without-p11-kit --without-tpm --without-tpm2 --without-idn --without-zlib --without-zstd --without-brotli --disable-doc --disable-guile --disable-libdane"
linux () { deps || return 1; src gnutls.tar.xz "$OUT/gnutls-linux"; native "$OUT/gnutls-linux" "./configure $CONF > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/gnutls-linux/make.log" "$OUT/gnutls-linux/configure.log"; }
wasm () {
  deps || return 1; src gnutls.tar.xz "$OUT/gnutls-wasm"; wasm_env_file
  in_wasm "$OUT/gnutls-wasm" "./configure $CROSS $CONF > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1" || first_errors "$OUT/gnutls-wasm/make.log" "$OUT/gnutls-wasm/configure.log"
}
test_linux () { native "$OUT/gnutls-linux" "make -k -j$JOBS check > test.log 2>&1"; summary "$OUT/gnutls-linux/test.log"; }
# The check programs are built first and then wrapped, so that the scripts of the suite start them.
test_host () {
  local root=$OUT/gnutls-wasm
  wasm_env_file
  in_wasm "$root" "$MAKE_WASM -k check TESTS= > check-build.log 2>&1"
  wrap "$root" $(wasm_programs "$root/tests") $(wasm_programs "$root/src") $(wasm_programs "$root/fuzz")
  chmod -R a+rwX "$root"
  in_wasm "$root" "PATH=$NODE_DIR:\$PATH HOSTRUN_SECONDS=120 make -k -j$JOBS check AM_MAKEFLAGS= > test.log 2>&1"
  summary "$root/test.log"
}
summary () { grep -E '^# (TOTAL|PASS|FAIL|XFAIL|ERROR|SKIP)' "$1" | awk '{n[$2]+=$3} END {for (k in n) print k, n[k]}'; grep -E '^(FAIL|ERROR)' "$1"; }
steps "$@"
