# nano 8.4.
. "$(dirname "$0")/common.sh"
fetch n/nano/nano_8.4.orig.tar.xz 5ad29222bbd55624d87ea677928b3106a743114d6c6f9b41f36c97be2a8e628d
src=$OUT/src/nano-8.4
build () {
  ncurses_flags
  configure_make nano "$src" --enable-utf8 --disable-nls --disable-libmagic
}
each build "$@"
