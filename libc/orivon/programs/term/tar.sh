# tar 1.35. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/common.sh"
fetch t/tar/tar_1.35+dfsg.orig.tar.xz 9ae57e981c1e73c0eebc2b26c9b0c4497fe310ef1d516ea430efb5470b71f7a8
src=$OUT/src/tar-1.35+dfsg
build () { configure_make tar "$src"; }
each build "$@"
