# findutils 4.10.0. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/common.sh"
fetch f/findutils/findutils_4.10.0.orig.tar.xz 1387e0b67ff247d2abde998f90dfbf70c1491391a59ddfecb8ae698789f0a4f5
src=$OUT/src/findutils-4.10.0
build () { configure_make findutils "$src"; }
each build "$@"
