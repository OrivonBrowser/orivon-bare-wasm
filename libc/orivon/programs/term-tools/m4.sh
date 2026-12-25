# m4 1.4.21. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/../term/common.sh"
fetch m/m4/m4_1.4.21.orig.tar.xz f25c6ab51548a73a75558742fb031e0625d6485fe5f9155949d6486a2408ab66
src=$OUT/src/m4-1.4.21
build () { configure_make m4 "$src"; }
each build "$@"
