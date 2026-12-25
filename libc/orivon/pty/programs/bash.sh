# bash 5.3 with its own readline.
. "$(dirname "$0")/common.sh"
fetch b/bash/bash_5.3.orig.tar.xz a70de6bb41f5e192534a5a1836b1d7fad9a8d4818a6e1506d70f38441552c17a
src=$OUT/src/bash-5.3
# A three-argument main does not link for wasm, and bash's own switch for that leaves `env` undeclared.
grep -q 'char \*\*env = environ;' "$src/shell.c" || sed -i 's/^  register int i;\n  int code, old_errexit_flag;/&/; /^  volatile int locally_skip_execution;/i #if defined (NO_MAIN_ENV_ARG)\n  char **env = environ;\n#endif' "$src/shell.c"
build () {
  local kind=$1; shift; local tic=$OUT/ncurses-$kind/install
  rm -rf "$OUT/bash-$kind"; mkdir -p "$OUT/bash-$kind"
  (cd "$OUT/bash-$kind"
   CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" "$src/configure" --without-bash-malloc --disable-nls "$@" > configure.log 2>&1
   build_make -j"$(nproc)" LOCAL_CFLAGS="${BUILDING_WASM:+-DNO_MAIN_ENV_ARG}" > make.log 2>&1)
}
build linux
( wasm_env; export CC_FOR_BUILD=cc bash_cv_getcwd_malloc=yes; build wasm --host=wasm32-wasi --build="$(cc -dumpmachine)" )
