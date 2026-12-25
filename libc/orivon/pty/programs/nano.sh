# GNU nano 8.4 over ncurses.
. "$(dirname "$0")/common.sh"
fetch n/nano/nano_8.4.orig.tar.xz 5ad29222bbd55624d87ea677928b3106a743114d6c6f9b41f36c97be2a8e628d
src=$OUT/src/nano-8.4
build () {
  local kind=$1; shift; local tic=$OUT/ncurses-$kind/install
  rm -rf "$OUT/nano-$kind"; mkdir -p "$OUT/nano-$kind"
  (cd "$OUT/nano-$kind"
   NCURSES_CFLAGS="-I$tic/include -I$tic/include/ncursesw" NCURSES_LIBS="-L$tic/lib -lncursesw" CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" "$src/configure" --disable-nls --disable-utf8 --disable-libmagic "$@" > configure.log 2>&1
   build_make GL_CFLAG_GNULIB_WARNINGS= -j"$(nproc)" > make.log 2>&1)
}
build linux
( wasm_env; export COMPAT="-include $ROOT/libc/orivon/pty/programs/nano.h" gl_cv_func_strcasecmp_works=yes; wasixcc -c -O1 "$ROOT/libc/orivon/pty/programs/nologin.c" -o "$OUT/nologin.o"; export LIBS="$OUT/nologin.o -L$OUT/ncurses-wasm/install/lib -lncursesw"; build wasm --host=wasm32-wasi --build="$(cc -dumpmachine)" )
