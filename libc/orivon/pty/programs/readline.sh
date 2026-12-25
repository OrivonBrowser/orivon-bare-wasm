# GNU readline 8.3 over ncurses (run ncurses.sh first), with its example programs.
. "$(dirname "$0")/common.sh"
fetch r/readline/readline_8.3.orig.tar.gz fe5383204467828cd495ee8d1d3c037a7eba1389c22bc6a041f627976f9061cc
src=$OUT/src/readline-8.3
build () {
  local kind=$1; shift; local tic=$OUT/ncurses-$kind/install
  rm -rf "$OUT/readline-$kind"; mkdir -p "$OUT/readline-$kind"
  (cd "$OUT/readline-$kind"
   CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" "$src/configure" --prefix="$PWD/install" --disable-shared --with-curses "$@" > configure.log 2>&1
   build_make -j"$(nproc)" SHLIB_LIBS=-lncursesw > make.log 2>&1; make install > install.log 2>&1
   mkdir -p ex; for e in rl rlbasic rlcat rl-callbacktest fileman; do
     env ${BUILDING_WASM:+WASIXCC_RUN_WASM_OPT=yes} ${CC:-cc} ${CFLAGS:--O1 -w -D_GNU_SOURCE} -DREADLINE_LIBRARY -DHAVE_CONFIG_H -I. -I"$src" -I"$src/examples" -I"$PWD/install/include" "$src/examples/$e.c" -L"$PWD" -lreadline -lhistory -L"$tic/lib" -lncursesw -o ex/$e > ex/$e.log 2>&1 || echo "$kind: $e did not build"
   done)
}
build linux
( wasm_env; build wasm --host=wasm32-wasi --build="$(cc -dumpmachine)" )
