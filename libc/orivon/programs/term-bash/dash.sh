# dash 0.5.12. It has no tests of its own: ash_test of BusyBox (ash-tests.sh) and posix.sh here run it.
. "$(dirname "$0")/../term/common.sh"
fetch d/dash/dash_0.5.12.orig.tar.gz 6a474ac46e8b0b32916c4c60df694c82058d3297d8b385b74508030ca4a8f28a
src=$OUT/src/dash-0.5.12
build () { configure_make dash "$src"; }
each build "$@"
