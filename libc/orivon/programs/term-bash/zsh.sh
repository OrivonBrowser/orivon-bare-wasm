# zsh 5.9 over ncurses (../term/ncurses.sh first), every module linked in: a build with fork() loads none at run time.
. "$(dirname "$0")/../term/common.sh"
fetch z/zsh/zsh_5.9.orig.tar.xz 9b8d1ecedd5b5e81fbf1918e876752a7dd948e05c1a0dba10ab863842d45acd5
src=$OUT/src/zsh-5.9
build () {
  local tic=$OUT/ncurses-$KIND/install dir=$OUT/zsh-$KIND
  rm -rf "$dir"; mkdir -p "$dir"
  (cd "$dir"
   set -- --prefix="$dir/install" --disable-dynamic --with-term-lib=ncursesw
   # Without a terminal, as here, the check for tcsetpgrp() on this computer cannot run.
   if [ $KIND = linux ]; then set -- --with-tcsetpgrp "$@"; else set -- --host="$HOST" --build="$BUILD" "$@"; fi
   CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" "$src/configure" "$@" > configure.log 2>&1 || { echo "$KIND zsh: configure failed ($dir/configure.log)"; exit 1; }
   # INSTALL's way to link a module in. Those that need a library no recipe here builds stay out.
   sed -i '/name=zsh\/\(db\/gdbm\|pcre\|cap\|attr\) /!s/link=\(dynamic\|no\) /link=static /' config.modules
   build_make > make.log 2>&1 || { echo "$KIND zsh: not built ($dir/make.log)"; grep -m8 -E 'error:|undefined symbol|\*\*\*' make.log | cut -c1-200; exit 1; })
}
each build "$@"
