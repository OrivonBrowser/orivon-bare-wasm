# bzip2 1.0.8, built with its own Makefile. tools-tests.sh runs its tests.
. "$(dirname "$0")/../term/common.sh"
fetch https://codeload.github.com/libarchive/bzip2/tar.gz/refs/tags/bzip2-1.0.8 db106b740252669664fd8f3a1c69fe7f689d5cd4b132f82ba82b9afba27627df
src=$OUT/src/bzip2-bzip2-1.0.8
build () {
  local dir=$OUT/bzip2-$KIND
  rm -rf "$dir"; cp -r "$src" "$dir"
  (cd "$dir" && build_make CC="${CC:-cc}" AR="${AR:-ar}" RANLIB="${RANLIB:-ranlib}" CFLAGS="-O1 -w -D_FILE_OFFSET_BITS=64" bzip2 bzip2recover > make.log 2>&1) || { echo "$KIND bzip2: not built ($dir/make.log)"; exit 1; }
}
each build "$@"
