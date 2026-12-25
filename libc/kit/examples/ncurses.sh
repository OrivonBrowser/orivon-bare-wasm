# ncurses 6.5, for programs on a terminal (bash, htop). The terminal descriptions are looked for where Linux has them,
# which the host provides, and never under ./deps.
. "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
fetch ncurses $ubuntu/n/ncurses/ncurses_6.5+20250216.orig.tar.gz b37baafa436e7133bb12a185cb8f60e1599b1947e9f0181c76f3190acf28b6eb
(cd ncurses && ORIVON_BUILD=${ORIVON_BUILD:-fork} orivon-configure --prefix="$ORIVON_PREFIX" --without-ada --without-cxx-binding --without-manpages --without-progs \
	--without-tests --without-debug --enable-widec --enable-overwrite --disable-db-install --with-default-terminfo-dir=/usr/share/terminfo --with-terminfo-dirs=/usr/share/terminfo &&
	make -j "$JOBS" && make install)
ln -sf libncursesw.a "$ORIVON_PREFIX/lib/libncurses.a"
