# less 668.
. "$(dirname "$0")/common.sh"
fetch https://www.greenwoodsoftware.com/less/less-668.tar.gz 2819f55564d86d542abbecafd82ff61e819a3eec967faa36cd3e68f1596a44b8
src=$OUT/src/less-668
build () {
  local tic=$OUT/ncurses-$KIND/install
  CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" configure_make less "$src"
}
each build "$@"
