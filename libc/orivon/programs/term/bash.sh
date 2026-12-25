# bash 5.3 with its own readline, and the small programs its tests use (tests.sh runs them).
. "$(dirname "$0")/common.sh"
fetch b/bash/bash_5.3.orig.tar.xz a70de6bb41f5e192534a5a1836b1d7fad9a8d4818a6e1506d70f38441552c17a
src=$OUT/src/bash-5.3
build () {
  local tic=$OUT/ncurses-$KIND/install dir=$OUT/bash-$KIND p shm=
  # bash takes memfd_create and keeps shm_open for where that fails, which it does not here. Naming shm_open alone would make
  # bash a program that shares memory, which starts slower.
  [ "$KIND" = linux ] || shm=ac_cv_func_shm_open=no
  CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" configure_make bash "$src" $shm
  for p in recho zecho printenv xcase; do
    (cd "$dir" && WASIXCC_RUN_WASM_OPT=yes ${CC:-cc} -O1 -w -D_GNU_SOURCE "$src/support/$p.c" -o $p > $p.log 2>&1) || echo "$KIND: $p did not build"
  done
}
each build "$@"
