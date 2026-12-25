#!/bin/bash
# Guile 3.0 and its own tests. guile.sh linux|wasm|test-linux|test-host
# It collects with bdw-gc, which finds pointers only in memory: wasm-opt writes the live ones to the stack
# (--spill-pointers), and scripts/wasm-ld puts the stack below the data, where the collector looks. `guile.sh gc` runs the
# collector's own test under the host.
# The collector's warning callback takes const char there; Guile's takes char, which clang refuses without the -Wno flag.
. "$(dirname "$0")/../lang2/common.sh"
# Ubuntu's copies of the releases, which this computer can reach: the files are the projects' own but for gmp's, without its manual.
POOL=http://archive.ubuntu.com/ubuntu/pool
V=3.0.10 URL=$POOL/universe/g/guile-3.0/guile-3.0_3.0.10%2breally3.0.10.orig.tar.xz SUM=55fa4e47d4fd4838ec076ceaf3a00cb28122fe11c0fe2b489afd6df898666a16 DIR=guile-3.0-3.0.10.orig

. "$ROOT/libc/orivon/programs/lang-perl/bdwgc.sh"
deps () {
  export WASIXCC_WASM_OPT_FLAGS=--spill-pointers
  # That copy lacks doc/, which its configure still writes a Makefile in.
  fetch $POOL/main/g/gmp/gmp_6.3.0%2bdfsg.orig.tar.xz bd2966e6d277f79328e894a5a9f3ba3fbf2ed2be81def5f48623e30c23fb1572
  mkdir -p "$OUT/src/gmp-6.3.0+dfsg/doc"; printf 'all install check clean:\n' > "$OUT/src/gmp-6.3.0+dfsg/doc/Makefile.in"
  dep gmp gmp-6.3.0+dfsg $POOL/main/g/gmp/gmp_6.3.0%2bdfsg.orig.tar.xz bd2966e6d277f79328e894a5a9f3ba3fbf2ed2be81def5f48623e30c23fb1572 --disable-assembly
  dep unistring libunistring-1.3 $POOL/main/libu/libunistring/libunistring_1.3.orig.tar.xz f245786c831d25150f3dfb4317cda1acc5e3f79a5da4ad073ddca58886569527
  bdwgc
}
# This copy has no generated files, so autoreconf writes them.
prepare () { tree $DIR $URL $SUM "$1"; [ -f "$1/configure" ] || sandbox "$1" sh -c "autoreconf -vif > autoreconf.log 2>&1"; }
linux () { prepare "$OUT/guile-linux"; sandbox "$OUT/guile-linux" sh -c "./configure --disable-shared > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/guile-linux/make.log" "$OUT/guile-linux/configure.log"; }
wasm () {
  wasm_env_file; deps; prepare "$OUT/guile-wasm"
  in_wasm "$OUT/guile-wasm" "export WASIXCC_WASM_OPT_FLAGS=--spill-pointers PKG_CONFIG_LIBDIR=\$PKG_CONFIG_LIBDIR:$ROOT/build/sysroots/sysroot/lib/wasm32-wasi/pkgconfig; ./configure $CROSS CFLAGS='-O2 -Wno-incompatible-function-pointer-types' CC_FOR_BUILD='$ROOT/libc/orivon/programs/lang-perl/guile-buildcc' --disable-shared --disable-jit --without-64-calls --without-threads GUILE_FOR_BUILD='$OUT/guile-linux/meta/guile' --with-libgmp-prefix='$OUT/deps' --with-libunistring-prefix='$OUT/deps' > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1" ||
    first_errors "$OUT/guile-wasm/make.log" "$OUT/guile-wasm/configure.log"
}
# The collector's gctest, one thread: the collector has no threads on WebAssembly (its own `#error`).
gc () {
  wasm_env_file; local dir=$OUT/gctest; tree $GC_DIR $GC_URL $GC_SUM "$dir"
  in_wasm "$dir" "WASIXCC_RUN_WASM_OPT=yes WASIXCC_WASM_OPT_FLAGS=--spill-pointers wasixcc -O2 -Iinclude -DALL_INTERIOR_POINTERS -DNO_EXECUTE_PERMISSION extra/gc.c tests/gctest.c -o gctest.wasm > build.log 2>&1" || { first_errors "$dir/build.log"; return 1; }
  on_host "$dir" 600 "\$HOSTRUN ./gctest.wasm > test.log 2>&1"; tail -5 "$dir/test.log"
}
results () { grep -E '^(Totals|passes|failures|unexpected|expected|unresolved|untested|unsupported|errors)|^(FAIL|ERROR|UNRESOLVED):' "$1" | tail -40 | cut -c1-200; }
test_linux () { sandbox "$OUT/guile-linux" sh -c "./check-guile > test.log 2>&1"; results "$OUT/guile-linux/test.log"; }
test_host () {
  local dir=$OUT/guile-wasm; host_env "$dir"
  sandbox "$dir" sh -c "ORIVON_CALL_CASTS=1 HOSTRUN_ROOT='$dir' SHIM='$SHIM' HOSTRUN_SECONDS=1800 GUILE_AUTO_COMPILE=0 GUILE_LOAD_PATH='$dir/module:$dir/test-suite' GUILE_LOAD_COMPILED_PATH='$dir/module' '$HERE/hostrun' '$dir/libguile/guile' --no-auto-compile -e main -s /test-suite/guile-test --test-suite /test-suite/tests --log-file /check-guile.log > test.log 2>&1"; results "$dir/test.log"
}
case ${1:-} in deps) wasm_env_file; deps; exit ;; gc) gc; exit ;; esac
steps "$@"
