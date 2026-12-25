# vim 9.1.1800, the terminal editor with its normal features. vim is built in its source folder, so in a copy of it.
. "$(dirname "$0")/common.sh"
FETCH_SKIP=(--exclude='*/runtime/doc' --exclude='*/runtime/lang' --exclude='*/runtime/spell' --exclude='*/runtime/tutor' --exclude='*/src/po')
fetch https://github.com/vim/vim/archive/refs/tags/v9.1.1800.tar.gz 37816d901e5deeae54415e210673a0a69f33deadc7b9ebae501008ac11273292
build () {
  local dir=$OUT/vim-$KIND tic=$OUT/ncurses-$KIND/install cross=
  rm -rf "$dir"; cp -r "$OUT/src/vim-9.1.1800/src" "$dir"
  # What configure can only learn by running a program it built.
  if [ $KIND = wasm ]; then
    cross="--host=$HOST --build=$BUILD"
    export vim_cv_toupper_broken=no vim_cv_terminfo=yes vim_cv_tgetent=zero vim_cv_getcwd_broken=no vim_cv_stat_ignores_slash=no \
      vim_cv_memmove_handles_overlap=yes vim_cv_bcopy_handles_overlap=yes vim_cv_memcpy_handles_overlap=no \
      vim_cv_uname_output=Linux vim_cv_uname_r_output=6 vim_cv_uname_m_output=wasm32 vim_cv_timer_create=yes
  fi
  (cd "$dir"
   CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" ./configure $cross --with-features=normal --with-tlib=ncursesw \
     --disable-gui --without-x --disable-nls --disable-gpm --disable-netbeans --disable-channel --without-wayland > configure.log 2>&1 || { echo "$KIND vim: configure failed"; exit 1; }
   build_make vim > make.log 2>&1 || { echo "$KIND vim: not built"; grep -m8 -E 'error:|undefined symbol|\*\*\*' make.log | cut -c1-200; exit 1; })
}
each build "$@"
