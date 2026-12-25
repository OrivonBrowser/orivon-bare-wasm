#!/bin/bash
# OpenSSL 3.5.2, which the programs below link. no-pic: its legacy provider is a shared library, which a build with fork cannot make; no-afalgeng: the engine needs linux/if_alg.h (GAPS). Its Configure has no name for this system: linux-generic32 is what a 32-bit Linux takes.
NAME=openssl URL=https://github.com/openssl/openssl/releases/download/openssl-3.5.2/openssl-3.5.2.tar.gz KIND=fork
SUM=c53a47e5e441c930c3928cf7bf6fb00e5d129b630e0aa873b08258656e7345ec
. "$(dirname "$0")/../serve-net/lib.sh"
linux () { :; }
host () { unpack host --exclude='*/fuzz/corpora' --exclude='*.pod' && wasm_env && cd "$CACHE/$NAME/host" && ./Configure linux-generic32 no-shared no-docs no-asm no-pic no-tests no-afalgeng no-engine --prefix="$WASM_DEPS" --libdir=lib && make -j "$JOBS" build_sw && make install_sw; }
# Its own tests (`make test`): the programs are linked with exceptions and no fork, which builds in minutes, and the
# harness of this computer's Perl starts each one on the host. OPENSSL_TESTS picks recipes, as TESTS does for make.
test_linux () { :; }
before_test_host () { mirrored; }
test_host () {
  local dir=$CACHE/$NAME/tests
  unpack tests --exclude='*/fuzz/corpora' --exclude='*.pod' || return
  if [ ! -x "$dir/apps/openssl" ]; then
    (KIND=eh; wasm_env && cd "$dir" && ./Configure linux-generic32 no-shared no-docs no-asm no-pic no-afalgeng no-engine no-dso -DHAVE_FORK=0 &&
      make -k -j "$JOBS" build_sw build_programs) > "$dir/build.log" 2>&1 || echo "not every program built: $dir/build.log"
  fi
  cd "$dir" && bash "$HERE/as-linux.sh" "$CACHE/$NAME/mirror" apps/openssl $(find test -maxdepth 1 -type f -perm -u+x ! -name '*.*') &&
    timeout -k 5 ${TEST_SECONDS:-3000} make run_tests HARNESS_JOBS="$JOBS" ${OPENSSL_TESTS:+TESTS="$OPENSSL_TESTS"}
}
recipe "$@"
