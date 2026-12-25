#!/bin/bash
# GnuPG 2.4.4 with its agent, over libgpg-error 1.47, libgcrypt 1.10.3, libassuan 2.5.6, libksba 1.6.6 and nPth 1.6; `make
# check` of libgcrypt and of GnuPG.
. "$(dirname "$0")/common.sh"
UBUNTU=http://archive.ubuntu.com/ubuntu/pool/main
deps () {
  get $UBUNTU/libg/libgpg-error/libgpg-error_1.47.orig.tar.bz2 9e3c670966b96ecc746c28c2c419541e3bcb787d1a73930f5e5f5e1bcbbb9bdb libgpg-error.tar.bz2
  get $UBUNTU/libg/libgcrypt20/libgcrypt20_1.10.3.orig.tar.bz2 8b0870897ac5ac67ded568dcfadf45969cfa8a6beb0fd60af2a9eadc2a3272aa libgcrypt.tar.bz2
  get $UBUNTU/liba/libassuan/libassuan_2.5.6.orig.tar.bz2 e9fd27218d5394904e4e39788f9b1742711c3e6b41689a31aa3380bd5aa4f426 libassuan.tar.bz2
  get $UBUNTU/libk/libksba/libksba_1.6.6.orig.tar.bz2 5dec033d211559338838c0c4957c73dfdc3ee86f73977d6279640c9cd08ce6a4 libksba.tar.bz2
  get $UBUNTU/n/npth/npth_1.6.orig.tar.bz2 1393abd9adcf0762d34798dc34fdcf4d0d22a8410721e76f1e3afcd1daa4e2d1 npth.tar.bz2
  get $UBUNTU/g/gnupg2/gnupg2_2.4.4.orig.tar.bz2 67ebe016ca90fa7688ce67a387ebd82c6261e95897db7b23df24ff335be85bc6 gnupg.tar.bz2
  lib libgpg-error libgpg-error.tar.bz2 --enable-install-gpg-error-config && lock_objects &&
  lib libgcrypt libgcrypt.tar.bz2 --disable-asm --disable-doc --with-libgpg-error-prefix=\$PREFIX &&
  lib libassuan libassuan.tar.bz2 --disable-doc --with-libgpg-error-prefix=\$PREFIX &&
  lib libksba libksba.tar.bz2 --with-libgpg-error-prefix=\$PREFIX &&
  lib npth npth.tar.bz2
}
# libgpg-error carries the size of a mutex for each system it knows. For another one it is told by the program it builds for
# that, run on the system itself: here the host.
lock_objects () {
  local d=$OUT/build-wasm-libgpg-error
  [ -f "$OUT/deps/.lock-objects" ] && return 0
  HOSTRUN_ROOT=$d SHIM=$SHIM "$DATA/../lang2/hostrun" "$d/src/gen-posix-lock-obj" > "$d/src/lock-obj-pub.native.h" && grep -q GPGRT_LOCK_INITIALIZER "$d/src/lock-obj-pub.native.h" || { echo "no lock objects"; return 1; }
  rm -f "$d/src/gpg-error.h"; chmod -R a+rwX "$d"
  wasm_env_file
  in_wasm "$d" "$MAKE_WASM > make2.log 2>&1 && make install > install.log 2>&1" || { first_errors "$d/make2.log"; return 1; }
  # What was built over the wrong size is built again.
  rm -f "$OUT/deps/.libgcrypt" "$OUT/deps/.libassuan" "$OUT/deps/.libksba" "$OUT/deps/.npth"; touch "$OUT/deps/.lock-objects"
}
CONF="--disable-doc --disable-ldap --disable-scdaemon --disable-tpm2d --disable-dirmngr --disable-gpgsm --disable-bzip2 --disable-zip --disable-sqlite"
prefixes () { echo "--with-libgpg-error-prefix=$1 --with-libgcrypt-prefix=$1 --with-libassuan-prefix=$1 --with-libksba-prefix=$1 --with-npth-prefix=$1"; }
linux () { deps || return 1; src gnupg.tar.bz2 "$OUT/gnupg-linux"; native "$OUT/gnupg-linux" "./configure $CONF $(prefixes "$OUT/deps-linux") > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/gnupg-linux/make.log" "$OUT/gnupg-linux/configure.log"; }
wasm () {
  deps || return 1; src gnupg.tar.bz2 "$OUT/gnupg-wasm"; wasm_env_file
  in_wasm "$OUT/gnupg-wasm" "PATH=$OUT/deps/bin:\$PATH ./configure $CROSS $CONF $(prefixes "$OUT/deps") > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1" || first_errors "$OUT/gnupg-wasm/make.log" "$OUT/gnupg-wasm/configure.log"
}
summary () { grep -E '^# (TOTAL|PASS|FAIL|XFAIL|ERROR|SKIP)|tests? (run|failed|passed|skipped)|^(FAIL|ERROR)' "$1" | head -40; }
test_linux () {
  native "$OUT/build-linux-libgcrypt" "make -k check > test.log 2>&1"; summary "$OUT/build-linux-libgcrypt/test.log"
  native "$OUT/gnupg-linux" "make -k check > test.log 2>&1"; summary "$OUT/gnupg-linux/test.log"
}
# The library's test programs run one by one; GnuPG's own runner (gpgscm) runs in the guest and starts gpg and the agent there.
test_host () {
  local root=$OUT/gnupg-wasm lg=$OUT/build-wasm-libgcrypt
  wasm_env_file
  in_wasm "$lg" "$MAKE_WASM -k check TESTS= > check-build.log 2>&1"
  wrap "$lg" $(wasm_programs "$lg/tests"); chmod -R a+rwX "$lg"
  in_wasm "$lg" "PATH=$NODE_DIR:\$PATH HOSTRUN_SECONDS=600 make -k check > test.log 2>&1"; summary "$lg/test.log"
  wrap "$root" $(wasm_programs "$root/tests"); chmod -R a+rwX "$root"
  in_wasm "$root" "PATH=$NODE_DIR:\$PATH HOSTRUN_SECONDS=1800 make -k check > test.log 2>&1"; summary "$root/test.log"
}
steps "$@"
