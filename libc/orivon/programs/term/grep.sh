# grep 3.12, with PCRE2 10.46 for -P. Its own tests are in its source folder (../term-tools/tests.sh runs them).
. "$(dirname "$0")/common.sh"
fetch p/pcre2/pcre2_10.46.orig.tar.gz 8d28d7f2c3b970c3a4bf3776bcbb5adfc923183ce74bc8df1ebaad8c1985bd07
fetch g/grep/grep_3.12.orig.tar.xz 2649b27c0e90e632eadcd757be06c6e9a4f48d941de51e7c0f83ff76408a07b9
src=$OUT/src/grep-3.12
build () {
  local pcre=$OUT/pcre2-wasm/install
  if [ $KIND = wasm ]; then
    configure_make pcre2 "$OUT/src/pcre2-10.46" --disable-shared --disable-jit
    make -C "$OUT/pcre2-wasm" install > "$OUT/pcre2-wasm/install.log" 2>&1
    PCRE_CFLAGS="-I$pcre/include" PCRE_LIBS="-L$pcre/lib -lpcre2-8" configure_make grep "$src"
  else configure_make grep "$src"; fi
}
each build "$@"
