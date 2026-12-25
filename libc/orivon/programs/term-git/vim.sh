# Vim 9.1, the terminal editor with every feature. It is built in a copy of its source. The answers below are the checks
# its configure makes by running a program, which a cross build cannot.
. "$(dirname "$0")/common.sh"
fetch v/vim/vim_9.1.0967.orig.tar.xz 45f4a66f9e5332cf7ff56e3939e6cf37201ed5f8a5f508882b4d744729125bcf
build () {
  local cross=()
  ncurses_flags
  copy_source vim "$OUT/src/vim-9.1.0967"
  cd "$dir"
  [ $KIND = linux ] || cross=(--host="$HOST" --build="$BUILD" vim_cv_toupper_broken=no vim_cv_terminfo=yes vim_cv_tgetent=zero
    vim_cv_getcwd_broken=no vim_cv_stat_ignores_slash=no vim_cv_memmove_handles_overlap=yes vim_cv_bcopy_handles_overlap=yes
    vim_cv_memcpy_handles_overlap=no)
  run_step configure.log ./configure --prefix="$dir/install" --with-features=huge --enable-gui=no --without-x --without-wayland \
    --disable-gpm --disable-sysmouse --disable-nls --disable-netbeans --with-tlib=ncursesw ${cross[@]+"${cross[@]}"}
  run_step make.log build_make
}
each build "$@"
