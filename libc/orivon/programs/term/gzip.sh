# gzip 1.14. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/common.sh"
fetch g/gzip/gzip_1.14.orig.tar.xz 01a7b881bd220bfdf615f97b8718f80bdfd3f6add385b993dcf6efd14e8c0ac6
src=$OUT/src/gzip-1.14
build () { configure_make gzip "$src"; }
each build "$@"
