# make 4.4.1. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/common.sh"
fetch m/make-dfsg/make-dfsg_4.4.1.orig.tar.xz 3b16b00ea1079af9f8096bbc71ff7cc00c249fc6a862003da3c42308a0adb0fe
src=$OUT/src/make-4.4.1
# This copy of the source comes without the manual, which its configure still asks for.
[ -f "$src/doc/Makefile.in" ] || { mkdir -p "$src/doc"; printf 'all install check clean mostlyclean distclean:\n\t@:\n' > "$src/doc/Makefile.in"; touch "$src/doc/make.1"; }
build () { configure_make make "$src"; }
each build "$@"
