# Expat, which D-Bus's library reads its configuration with: built static into $OUT/deps.
expat () {
  [ -f "$OUT/deps/.expat" ] && return 0
  wasm_env_file; tree libexpat-R_2_6_4 https://codeload.github.com/libexpat/libexpat/tar.gz/refs/tags/R_2_6_4 372b18f6527d162fa9658f1c74d22a37429b82d822f5a1e1fc7e00f6045a06a2 "$OUT/dep-expat"
  own "$OUT/dep-expat" "$OUT/deps"
  in_wasm "$OUT/dep-expat" "cmake -S expat -B build -DCMAKE_TOOLCHAIN_FILE=$ROOT/libc/orivon/programs/serve/wasix.cmake -DCMAKE_INSTALL_PREFIX='$OUT/deps' -DEXPAT_SHARED_LIBS=OFF -DEXPAT_BUILD_TESTS=OFF -DEXPAT_BUILD_TOOLS=OFF -DEXPAT_BUILD_EXAMPLES=OFF > configure.log 2>&1 && cmake --build build -j$JOBS > make.log 2>&1 && cmake --install build > install.log 2>&1" && touch "$OUT/deps/.expat"
}
