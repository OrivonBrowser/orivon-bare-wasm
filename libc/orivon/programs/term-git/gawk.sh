# GNU awk 5.3.2 as Ubuntu packs it, which git's test scripts and others call.
. "$(dirname "$0")/common.sh"
fetch g/gawk/gawk_5.3.2.orig.tar.xz 3b2a95bc6de68e2dc833ce547e366d62001274f8b892c6424f34f70d321cda70
src=$OUT/src/gawk-5.3.2
# Its manual is left out of the packed source, so only the program is made.
build () { MAKE_ARGS=(-C support all); configure_make gawk "$src" --disable-nls --disable-mpfr; run_step "$OUT/gawk-$KIND/prog.log" make -C "$OUT/gawk-$KIND" gawk; }
each build "$@"
