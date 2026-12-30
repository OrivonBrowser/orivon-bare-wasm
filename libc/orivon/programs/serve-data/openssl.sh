#!/bin/bash
# OpenSSL 3.5.2 and `make run_tests`. Its Configure has no name for this system: linux-generic32 is what a 32-bit Linux takes.
# TESTS=<names> picks some.
. "$(dirname "$0")/common.sh"
tar_it () { get https://github.com/openssl/openssl/releases/download/openssl-3.5.2/openssl-3.5.2.tar.gz c53a47e5e441c930c3928cf7bf6fb00e5d129b630e0aa873b08258656e7345ec openssl.tgz; }
# GAPS: no linux/if_alg.h for the AF_ALG engine, and a build with fork refuses the -fPIC of a loadable test module.
CONF="no-shared no-module no-docs no-asm no-afalgeng --libdir=lib"
linux () { tar_it; src openssl.tgz "$OUT/openssl-linux"; native "$OUT/openssl-linux" "./config $CONF > configure.log 2>&1 && make -j$JOBS build_sw > make.log 2>&1" || first_errors "$OUT/openssl-linux/make.log" "$OUT/openssl-linux/configure.log"; }
wasm () {
  tar_it; wasm_env_file
  # An hour of linking: a tree already configured is gone on with.
  [ -f "$OUT/openssl-wasm/configdata.pm" ] || src openssl.tgz "$OUT/openssl-wasm"
  if [ "$(id -u)" = 0 ]; then chown -R orv "$OUT/deps"; fi
  # GAPS: -ldl and -lpthread are named by linux-generic32 itself; nothing is taken from them here.
  in_wasm "$OUT/openssl-wasm" "{ [ -f configdata.pm ] || ./Configure linux-generic32 $CONF --prefix='$OUT/deps' --openssldir=/etc/ssl > configure.log 2>&1; } && $MAKE_WASM build_sw > make.log 2>&1 && make install_sw > install.log 2>&1" || first_errors "$OUT/openssl-wasm/make.log" "$OUT/openssl-wasm/configure.log"
}
test_linux () { native "$OUT/openssl-linux" "make run_tests HARNESS_JOBS=2 ${TESTS:+TESTS='$TESTS'} > test.log 2>&1"; tail -30 "$OUT/openssl-linux/test.log"; }
test_host () {
  local root=$OUT/openssl-wasm p
  wrap "$root" $(wasm_programs "$root/apps") $(wasm_programs "$root/test") $(wasm_programs "$root/fuzz") $(wasm_programs "$root/util")
  chmod -R a+rwX "$root"
  sandbox "$root" env HOSTRUN_SECONDS=900 timeout -k 5 7200 sh -c "make run_tests HARNESS_JOBS=2 ${TESTS:+TESTS='$TESTS'} > test.log 2>&1"
  tail -60 "$root/test.log"
}
steps "$@"
