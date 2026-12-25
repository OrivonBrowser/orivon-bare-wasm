#!/bin/bash
# PHP 8.4 and its own tests. php.sh linux|wasm|test-linux|test-host [test folders]
. "$(dirname "$0")/common.sh"
# The source of the tag, so it takes autoconf, bison and re2c to make the generated files.
V=8.4.14 URL=https://codeload.github.com/php/php-src/tar.gz/refs/tags/php-8.4.14 SUM=22bd132176a2ff5140dd38d30213364ce1119edda4521280d5249bc1f55721e9
source_tree () { fetch "$URL" $SUM php_src_8.4.14.tar.gz; rm -rf "$1"; cp -a "$OUT/src/php-src-php-$V" "$1"; own "$1"; sandbox "$1" sh -c "./buildconf --force > buildconf.log 2>&1"; }
OPTS="--disable-all --enable-cli --disable-cgi --disable-phpdbg --enable-pcntl --enable-posix --enable-sockets --enable-shmop --enable-sysvmsg --enable-sysvsem --enable-sysvshm --enable-ctype --enable-tokenizer --enable-filter --with-zlib --without-pcre-jit"
TESTS="Zend/tests ext/standard/tests ext/pcntl ext/posix ext/sockets ext/shmop ext/sysvshm sapi/cli"

linux () { source_tree "$OUT/php-linux"; sandbox "$OUT/php-linux" sh -c "./configure $OPTS > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/php-linux/make.log" "$OUT/php-linux/configure.log"; }
wasm () {
  wasm_env_file; zlib; source_tree "$OUT/php-wasm"
  in_wasm "$OUT/php-wasm" "export ZLIB_CFLAGS=-I$OUT/deps/include ZLIB_LIBS='-L$OUT/deps/lib -lz'; ./configure $CROSS $OPTS > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1" ||
    first_errors "$OUT/php-wasm/make.log" "$OUT/php-wasm/configure.log"
}
results () { grep -E '^(Number of tests|Tests (skipped|warned|failed|passed)|Expected fail)' "$1"; grep -E '^FAIL' "$1" | head -40 | cut -c1-160; }
test_linux () { sandbox "$OUT/php-linux" sh -c "NO_INTERACTION=1 SKIP_ONLINE_TESTS=1 ./sapi/cli/php -n run-tests.php -q -j$JOBS -p ./sapi/cli/php -n ${*:-$TESTS} > test.log 2>&1"; results "$OUT/php-linux/test.log"; }
test_host () {
  local dir=$OUT/php-wasm; mkdir -p "$dir/tmp"; own "$dir/tmp"
  cp "$dir/sapi/cli/php" "$dir/php.wasm"
  on_host "$dir" 3000 "NO_INTERACTION=1 SKIP_ONLINE_TESTS=1 \$HOSTRUN '$dir/php.wasm' -n /run-tests.php -q -j3 -p /php.wasm -n ${*:-$TESTS} > test.log 2>&1"; results "$dir/test.log"
}
steps "$@"
