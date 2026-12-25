#!/bin/bash
# memcached 1.6.39 over libevent 2.1.12, and its test suite (testapp and t/*.t).
. "$(dirname "$0")/common.sh"
tar_it () {
  get https://github.com/libevent/libevent/releases/download/release-2.1.12-stable/libevent-2.1.12-stable.tar.gz 92e6de1be9ec176428fd2367677e61ceffc2ee1cb119035037a27d346b0403bb libevent.tgz
  get https://codeload.github.com/memcached/memcached/tar.gz/refs/tags/1.6.39 da7dc3dbcd4ccb25546eb74f54bc54b342feaa3ded2da3fc0ddd19f6b15b5b8e memcached.tgz
  lib libevent libevent.tgz --disable-openssl --disable-samples
}
# The archive is a tag of the repository, which has no configure yet.
tree_it () {
  src memcached.tgz "$1"
  sandbox "$1" sh -c "echo 'm4_define([VERSION_NUMBER], [1.6.39])' > version.m4 && aclocal && autoheader && automake --foreign --add-missing && autoconf" > "$1.autogen.log" 2>&1
}
linux () { tar_it || return 1; tree_it "$OUT/memcached-linux"; native "$OUT/memcached-linux" "./configure --disable-docs --with-libevent='$OUT/deps-linux' > configure.log 2>&1 && make -j$JOBS > make.log 2>&1 && make -j$JOBS memcached-debug testapp sizes timedrun > check.log 2>&1" || first_errors "$OUT/memcached-linux/make.log" "$OUT/memcached-linux/check.log" "$OUT/memcached-linux/configure.log"; }
wasm () {
  tar_it || return 1; tree_it "$OUT/memcached-wasm"; wasm_env_file
  in_wasm "$OUT/memcached-wasm" "./configure $CROSS --disable-docs --disable-coverage --with-libevent='$OUT/deps' > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1 && $MAKE_WASM memcached-debug testapp sizes timedrun > check.log 2>&1" || first_errors "$OUT/memcached-wasm/make.log" "$OUT/memcached-wasm/check.log" "$OUT/memcached-wasm/configure.log"
}
test_linux () { native "$OUT/memcached-linux" "timeout -k 5 1200 make test > test.log 2>&1"; tail -30 "$OUT/memcached-linux/test.log"; }
# The programs `make test` runs; make itself would compile anew what the scripts replaced. testapp runs in the guest, which has
# no shell, so the server it starts is the wasm file itself; the Perl tests start the scripts.
test_host () {
  local root=$OUT/memcached-wasm
  wrap "$root" "$root/testapp" "$root/sizes" "$root/timedrun"
  [ ! -f "$root/memcached-debug.wasm" ] || mv -f "$root/memcached-debug.wasm" "$root/memcached-debug"
  chmod -R a+rwX "$root"
  native "$root" "PATH=$NODE_DIR:\$PATH; export HOSTRUN_SECONDS=300; timeout -k 5 400 ./testapp > testapp.log 2>&1; echo testapp \$?"
  grep -E "^not ok|Assert" "$root/testapp.log"; echo "$(grep -c '^ok' "$root/testapp.log") ok"
  wrap "$root" "$root/memcached" "$root/memcached-debug"
  # A Unix socket of a program on the host is not one of this computer's, so the Perl tests, which run natively, are told the
  # server has none: they then speak TCP.
  sed -i '1a [ "$*" != -h ] || [ -n "${HELPED:-}" ] || { HELPED=1 "$0" -h 2>\&1 | grep -vi unix-socket; exit 0; }' "$root/memcached" "$root/memcached-debug"
  chmod -R a+rwX "$root"
  native "$root" "PATH=$NODE_DIR:\$PATH; export HOSTRUN_SECONDS=300; timeout -k 5 2400 prove --timer ./t > test.log 2>&1"
  tail -n 60 "$root/test.log"
}
steps "$@"
