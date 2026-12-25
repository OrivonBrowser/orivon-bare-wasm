# diffutils 3.12. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/common.sh"
fetch d/diffutils/diffutils_3.12.orig.tar.xz 7c8b7f9fc8609141fdea9cece85249d308624391ff61dedaf528fcb337727dfd
src=$OUT/src/diffutils-3.12
build () { configure_make diffutils "$src"; }
each build "$@"
