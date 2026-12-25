# sed 4.9. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/common.sh"
fetch s/sed/sed_4.9.orig.tar.xz 6e226b732e1cd739464ad6862bd1a1aba42d7982922da7a53519631d24975181
src=$OUT/src/sed-4.9
build () { configure_make sed "$src"; }
each build "$@"
