# less 668.
. "$(dirname "$0")/common.sh"
fetch l/less/less_668.orig.tar.gz 2819f55564d86d542abbecafd82ff61e819a3eec967faa36cd3e68f1596a44b8
src=$OUT/src/less-668
build () {
  ncurses_flags
  configure_make less "$src"
}
each build "$@"
