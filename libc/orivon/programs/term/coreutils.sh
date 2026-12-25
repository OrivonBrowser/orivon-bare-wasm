# coreutils 9.7. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/common.sh"
fetch c/coreutils/coreutils_9.7.orig.tar.xz e8bb26ad0293f9b5a1fc43fb42ba970e312c66ce92c1b0b16713d7500db251bf
src=$OUT/src/coreutils-9.7
build () { configure_make coreutils "$src"; }
each build "$@"
