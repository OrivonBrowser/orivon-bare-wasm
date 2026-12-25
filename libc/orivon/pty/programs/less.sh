# less 668 over ncurses.
. "$(dirname "$0")/common.sh"
fetch l/less/less_710+really668.orig.tar.gz 2819f55564d86d542abbecafd82ff61e819a3eec967faa36cd3e68f1596a44b8
src=$OUT/src/less-668
build () {
  local kind=$1; shift; local tic=$OUT/ncurses-$kind/install
  rm -rf "$OUT/less-$kind"; mkdir -p "$OUT/less-$kind"
  (cd "$OUT/less-$kind"; CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" LIBS=-lncursesw "$src/configure" "$@" > configure.log 2>&1; build_make -j"$(nproc)" > make.log 2>&1)
}
build linux
( wasm_env; build wasm --host=wasm32-wasi --build="$(cc -dumpmachine)" )
