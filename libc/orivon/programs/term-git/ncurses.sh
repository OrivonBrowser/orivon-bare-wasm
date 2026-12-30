# ncurses 6.5. It reads the descriptions a tab has, in /etc/terminfo, and has those most sites use built in too. Its test/
# programs are built too: they are its test suite, run by hand on a terminal.
. "$(dirname "$0")/common.sh"
fetch n/ncurses/ncurses_6.5+20250216.orig.tar.gz b37baafa436e7133bb12a185cb8f60e1599b1947e9f0181c76f3190acf28b6eb
src=$OUT/src/ncurses-6.5-20250216
build () {
  local wasm=; [ $KIND = linux ] || wasm="--with-build-cc=cc --disable-stripping"
  configure_make ncurses "$src" --without-ada --without-cxx-binding --without-manpages --without-debug --disable-db-install --enable-overwrite --without-shared \
    --enable-widec --with-fallbacks=xterm,xterm-256color,vt100,vt220,screen,screen-256color,tmux,linux,ansi,dumb \
    --with-terminfo-dirs=/etc/terminfo:/usr/share/terminfo --with-default-terminfo-dir=/usr/share/terminfo $wasm
  cd "$OUT/ncurses-$KIND"
  run_step install.log make install.libs install.includes
  ln -sf libncursesw.a install/lib/libncurses.a
  ln -sf libncursesw.a install/lib/libtinfo.a
  (cd test && run_step make.log build_make -k) || echo "ncurses $KIND: not every test program built"
}
each build "$@"
