# GNU readline 8.3 over ncurses (ncurses.sh first), with its example programs. readline has no tests of its own: bash's are
# the ones that exercise it, and the examples are driven by hand.
. "$(dirname "$0")/common.sh"
fetch r/readline/readline_8.3.orig.tar.gz fe5383204467828cd495ee8d1d3c037a7eba1389c22bc6a041f627976f9061cc
src=$OUT/src/readline-8.3
build () {
  local tic=$OUT/ncurses-$KIND/install dir=$OUT/readline-$KIND e
  MAKE_ARGS=(SHLIB_LIBS=-lncursesw)
  CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" configure_make readline "$src" --disable-shared --with-curses
  make -C "$dir" install > "$dir/install.log" 2>&1
  mkdir -p "$dir/ex"
  for e in rl rlbasic rlcat rl-callbacktest fileman rlptytest; do
    (cd "$dir" && WASIXCC_RUN_WASM_OPT=yes ${CC:-cc} ${CFLAGS:--O1 -w -D_GNU_SOURCE} -DREADLINE_LIBRARY -DHAVE_CONFIG_H -I. -I"$src" -I"$src/examples" -I"$dir/install/include" \
      "$src/examples/$e.c" -L"$dir" -lreadline -lhistory -L"$tic/lib" -lncursesw -o ex/$e > ex/$e.log 2>&1) || echo "$KIND: example $e did not build"
  done
}
each build "$@"
