# xz 5.8.1. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/../term/common.sh"
fetch x/xz-utils/xz-utils_5.8.1.orig.tar.xz 0b54f79df85912504de0b14aec7971e3f964491af1812d83447005807513cd9e
src=$OUT/src/xz-5.8.1
build () { configure_make xz "$src"; }
each build "$@"
