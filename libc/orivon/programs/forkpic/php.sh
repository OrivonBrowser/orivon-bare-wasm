#!/bin/bash
# PHP 8.4 with its extensions as shared modules (pcntl, posix, sockets, System V, shmop, ctype and others), opcache off, and
# PHP's own tests of them. No source file is changed. Needs autoconf, bison and re2c.
#
#   bash libc/orivon/programs/forkpic/php.sh [fetch] [linux] [host] [test-linux] [test-host]
#
# PHP_TESTS names folders of the source's tests.
. "$(dirname "$0")/lib.sh"
NAME=php-so
URL=https://codeload.github.com/php/php-src/tar.gz/refs/tags/php-8.4.14
SUM=22bd132176a2ff5140dd38d30213364ce1119edda4521280d5249bc1f55721e9
ROOTFS=$CACHE/$NAME/rootfs
MODULES="pcntl posix sockets shmop sysvmsg sysvsem sysvshm ctype tokenizer filter bcmath calendar"
TESTS=${PHP_TESTS:-"ext/pcntl ext/posix ext/sockets ext/shmop ext/sysvmsg ext/sysvsem ext/sysvshm ext/ctype ext/tokenizer ext/filter ext/bcmath ext/calendar ext/standard/tests/general_functions ext/standard/tests/streams"}
OPTS="--disable-all --enable-cli --disable-cgi --disable-phpdbg --without-pcre-jit"
for m in $MODULES; do OPTS="$OPTS --enable-$m=shared"; done

fetch_all () { fetch; }
linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./buildconf --force && ./configure $OPTS && make -j"$JOBS"; }
host () {
  unpack host || return 1
  cd "$CACHE/$NAME/host" && { [ -f configure ] || ./buildconf --force; } || return 1
  # GAPS: the compiler does not define __linux__, without which PHP takes an accepted socket for one that inherited the
  # listener's O_NONBLOCK; and ext/sockets needs linux/filter.h, which the sysroot lacks.
  local gaps=$CACHE/$NAME/gaps/linux; mkdir -p "$gaps"
  [ -f "$ROOT/build/sysroots/sysroot-forkpic/include/linux/filter.h" ] || cp /usr/include/linux/filter.h /usr/include/linux/bpf_common.h "$gaps/"
  ( wasm_env; export CPPFLAGS="-D__linux__ -I$CACHE/$NAME/gaps"
    [ -f config.status ] || ./configure --host=wasm32-unknown-linux-musl --build="$(cc -dumpmachine)" $OPTS || exit 1
    make -j"$JOBS" )
}
# run-tests loads the modules the ini file names, as `make test` does.
ini () { local m; echo "extension_dir=$1"; for m in $MODULES; do echo "extension=$m.so"; done; echo "opcache.enable=0"; }
settings () { local m; echo -n "-d extension_dir=$1"; for m in $MODULES; do echo -n " -d extension=$m.so"; done; }
results () { grep -E '^(Number of tests|Tests (skipped|warned|failed|passed)|Expected fail)' "$1"; grep -E '^FAIL' "$1" | sed 's/^FAIL //' | sort; }
test_linux () {
  cd "$CACHE/$NAME/linux" || return 1
  NO_INTERACTION=1 SKIP_ONLINE_TESTS=1 ./sapi/cli/php -n run-tests.php -q -j"$JOBS" -p "$PWD/sapi/cli/php" -n $(settings "$PWD/modules") $TESTS > "$CACHE/$NAME/log/tests.linux" 2>&1
  results "$CACHE/$NAME/log/tests.linux"
}
test_host () {
  local src=$CACHE/$NAME/host d
  rm -rf "$ROOTFS"; mkdir -p "$ROOTFS"; shell "$ROOTFS"; mkdir -p "$ROOTFS/modules" "$ROOTFS/usr/local/bin"
  cp "$src/run-tests.php" "$ROOTFS/"; cp "$src/sapi/cli/php" "$ROOTFS/usr/local/bin/php"; cp "$src"/modules/*.so "$ROOTFS/modules/"
  for d in ext/standard/tests $TESTS; do mkdir -p "$ROOTFS/$(dirname "$d")"; [ -d "$ROOTFS/$d" ] || cp -a "$src/$d" "$ROOTFS/$d"; done
  cp -a "$src/sapi" "$ROOTFS/"; rm -rf "$ROOTFS/sapi/cli/.libs" "$ROOTFS"/sapi/cli/*.o
  wasm 3000 "$ROOTFS" --env PATH=/usr/local/bin:/bin --env HOME=/tmp --env TMPDIR=/tmp --env NO_INTERACTION=1 --env SKIP_ONLINE_TESTS=1 --argv0 php "$ROOTFS/usr/local/bin/php" -n /run-tests.php -q -j3 -p /usr/local/bin/php -n $(settings /modules) $TESTS < /dev/null > "$CACHE/$NAME/log/tests.host" 2>&1
  results "$CACHE/$NAME/log/tests.host"
}
[ $# = 0 ] && set -- fetch_all linux host test-linux test-host
for step; do case $step in fetch|fetch_all) fetch_all || exit 1 ;; *) recipe "$step" || exit 1 ;; esac; done
