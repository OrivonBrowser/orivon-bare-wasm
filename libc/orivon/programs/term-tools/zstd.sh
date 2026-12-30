# zstd 1.5.6, built with its own Makefile. tools-tests.sh runs its tests.
. "$(dirname "$0")/../term/common.sh"
fetch https://codeload.github.com/facebook/zstd/tar.gz/refs/tags/v1.5.6 30f35f71c1203369dc979ecde0400ffea93c27391bfd2ac5a9715d2173d92ff7
src=$OUT/src/zstd-1.5.6
build () {
  local dir=$OUT/zstd-$KIND
  rm -rf "$dir"; cp -r "$src" "$dir"
  (cd "$dir" && build_make -C programs CC="${CC:-cc}" AR="${AR:-ar}" CFLAGS=-O1 HAVE_ZLIB=0 HAVE_LZMA=0 HAVE_LZ4=0 zstd > make.log 2>&1) || { echo "$KIND zstd: not built ($dir/make.log)"; exit 1; }
}
each build "$@"
