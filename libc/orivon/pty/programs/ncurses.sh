# ncurses 6.5, with the terminal descriptions most sites use built in: a site serves no /usr/share/terminfo.
. "$(dirname "$0")/common.sh"
fetch n/ncurses/ncurses_6.5+20250216.orig.tar.gz b37baafa436e7133bb12a185cb8f60e1599b1947e9f0181c76f3190acf28b6eb
src=$OUT/src/ncurses-6.5-20250216
opts="--without-ada --without-cxx-binding --without-manpages --without-debug --with-fallbacks=xterm,xterm-256color,vt100,vt220,screen,screen-256color,tmux,linux,ansi,dumb --disable-db-install --enable-overwrite --without-shared"
build () { local kind=$1; rm -rf "$OUT/ncurses-$1"; mkdir -p "$OUT/ncurses-$1"; (cd "$OUT/ncurses-$1"; shift; "$src/configure" --prefix="$PWD/install" $opts "$@" > configure.log 2>&1; build_make -k -j"$(nproc)" > make.log 2>&1 || echo "$kind: some did not build (make.log)"; make install > install.log 2>&1 || true; ln -sf libncursesw.a install/lib/libncurses.a); }
build linux
( wasm_env; build wasm --host=wasm32-wasi --build="$($src/config.guess)" --with-build-cc=cc --disable-stripping )
