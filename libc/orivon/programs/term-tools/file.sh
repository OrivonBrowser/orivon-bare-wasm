# file 5.45: libmagic, the file program and its compiled magic. A cross build compiles the magic with a build of the same
# version for this computer (file.sh linux first). tools-tests.sh runs its tests.
. "$(dirname "$0")/../term/common.sh"
fetch f/file/file_5.45.orig.tar.gz fc97f51029bb0e2c9f4e3bffefdaf678f0e039ee872b9de5c002a6d09c784d82
src=$OUT/src/file-5.45
build () {
  if [ $KIND = wasm ]; then MAKE_ARGS=(FILE_COMPILE="$OUT/file-linux/src/file"); fi
  configure_make file "$src" --disable-shared --enable-static --disable-libseccomp --disable-zlib --disable-bzlib --disable-xzlib --disable-zstdlib --disable-lzlib
}
each build "$@"
