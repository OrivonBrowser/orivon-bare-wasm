#!/bin/bash
# GMP 6.3 and its own tests. gmp.sh linux|wasm|test-linux|test-host
. "$(dirname "$0")/common.sh"
V=6.3.0 URL=$UBUNTU/g/gmp/gmp_6.3.0+dfsg.orig.tar.xz SUM=bd2966e6d277f79328e894a5a9f3ba3fbf2ed2be81def5f48623e30c23fb1572

# The tarball leaves the manual out, and configure still wants its makefile.
nodoc () { mkdir -p "$1/doc" && printf 'all check install distclean clean:\n' > "$1/doc/Makefile.in"; }
linux () { tree gmp-$V+dfsg $URL $SUM "$OUT/gmp-linux"; nodoc "$OUT/gmp-linux"; sandbox "$OUT/gmp-linux" sh -c "./configure --disable-shared --disable-assembly > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/gmp-linux/make.log"; }
wasm () {
  wasm_env_file; tree gmp-$V+dfsg $URL $SUM "$OUT/gmp-wasm"; nodoc "$OUT/gmp-wasm"
  in_wasm "$OUT/gmp-wasm" "./configure $CROSS --disable-shared --disable-assembly > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1" || first_errors "$OUT/gmp-wasm/make.log" "$OUT/gmp-wasm/configure.log"
}
test_linux () { sandbox "$OUT/gmp-linux" sh -c "make -k -j$JOBS check > test.log 2>&1"; grep -E '^# (TOTAL|PASS|FAIL|XFAIL|ERROR|SKIP)' "$OUT/gmp-linux/test.log" | awk '{n[$2]+=$3} END {for (k in n) print k, n[k]}'; }
test_host () {
  local dir=$OUT/gmp-wasm; host_env "$dir"; wasm_env_file
  in_wasm "$dir" "HOSTRUN_ROOT='$dir' SHIM='$SHIM' $MAKE_WASM -k check LOG_COMPILER='$HERE/hostrun' > test.log 2>&1"
  grep -E '^# (TOTAL|PASS|FAIL|XFAIL|ERROR|SKIP)' "$dir/test.log" | awk '{n[$2]+=$3} END {for (k in n) print k, n[k]}'; grep -E '^FAIL' "$dir/test.log" | head -20
}
steps "$@"
