# patch 2.8. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/../term/common.sh"
fetch p/patch/patch_2.8.orig.tar.xz f87cee69eec2b4fcbf60a396b030ad6aa3415f192aa5f7ee84cad5e11f7f5ae3
src=$OUT/src/patch-2.8
build () { configure_make patch "$src"; }
each build "$@"
