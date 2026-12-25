#!/bin/bash
# ICU 76 and its own tests. icu.sh linux|wasm|test-linux|test-host
. "$(dirname "$0")/common.sh"
URL=https://github.com/unicode-org/icu/releases/download/release-76-1/icu4c-76_1-src.tgz SUM=dfacb46bfe4747410472ce3e1144bf28a102feeaa4e3875bac9b4c6cf30f4f3e
OPTS="--disable-shared --enable-static --disable-samples --with-data-packaging=archive"

linux () { fetch $URL $SUM; rm -rf "$OUT/icu-linux"; mkdir -p "$OUT/icu-linux"; sandbox "$OUT/icu-linux" sh -c "'$OUT/src/icu/source/configure' $OPTS > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/icu-linux/make.log"; }
wasm () {
  wasm_env_file; fetch $URL $SUM; rm -rf "$OUT/icu-wasm"; mkdir -p "$OUT/icu-wasm"
  in_wasm "$OUT/icu-wasm" "export WASIXCC_WASM_EXCEPTIONS=yes; '$OUT/src/icu/source/configure' $CROSS $OPTS --with-cross-build='$OUT/icu-linux' > configure.log 2>&1 && make -j$JOBS > make.log 2>&1 || { make -C extra/uconv PKGDATA_OPTS='-w -O pkgdata.inc' >> make.log 2>&1 && make -j$JOBS >> make.log 2>&1; }" || first_errors "$OUT/icu-wasm/make.log" "$OUT/icu-wasm/configure.log"
}
results () { grep -E 'Errors in|errors? (found|in)|Total number|OK:  All|^\[|TOTAL' "$1" | tail -20 | cut -c1-200; }
test_linux () { sandbox "$OUT/icu-linux" sh -c "make -k check > test.log 2>&1"; results "$OUT/icu-linux/test.log"; }
# The tests name their data by the folders they were built in, so the folder the program sees as `/` holds those paths.
# The test programs and their data are built first, with this computer's tools writing the data; then each program is run.
test_host () {
  local dir=$OUT/icu-wasm root=$OUT/icu-root; wasm_env_file
  in_wasm "$dir" "export WASIXCC_WASM_EXCEPTIONS=yes; make -C test -k -j$JOBS > testbuild.log 2>&1"
  rm -rf "$root"; mkdir -p "$root/tmp" "$root$OUT/src/icu" "$root$dir/data"
  cp -a "$OUT/src/icu/source" "$root$OUT/src/icu/"; cp -a "$dir/test" "$root$dir/"; cp -a "$dir/data/out" "$root$dir/data/"
  own "$root"; host_env "$root"
  local t; for t in iotest cintltst intltest; do
    sandbox "$root$dir/test/$t" sh -c ". '$OUT/wasm-env.sh'; export HOSTRUN_ROOT='$root' SHIM='$SHIM' HOSTRUN_SECONDS=2400 ICU_DATA='$dir/data/out/' TZ=PST8PDT; '$HERE/hostrun' ./$t -w > ../../$t.log 2>&1"; echo "$t $?"
    grep -A40 'Errors in\|Errors total' "$root$dir/$t.log" | tail -20
  done
}
steps "$@"
