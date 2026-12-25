# gawk 5.3.2. Its own tests are in its source folder (tests.sh says how they are run here).
. "$(dirname "$0")/common.sh"
fetch g/gawk/gawk_5.3.2.orig.tar.xz 3b2a95bc6de68e2dc833ce547e366d62001274f8b892c6424f34f70d321cda70
src=$OUT/src/gawk-5.3.2
# This copy of the source has no manual, so doc/ is left out; the extensions need shared libraries.
build () {
  MAKE_ARGS=("SUBDIRS=support .")
  # configure asks whether printf has %a and %F by running a program, and takes "no" where it cannot: ours has both.
  [ $KIND = linux ] || export CPPFLAGS="-DPRINTF_HAS_A_FORMAT=1 -DPRINTF_HAS_F_FORMAT=1"
  configure_make gawk "$src"
  [ $KIND = wasm ] || make -C "$OUT/gawk-linux/extension" -j"$JOBS" > "$OUT/gawk-linux/extension.log" 2>&1 || echo "linux gawk: the extensions did not build"
}
each build "$@"
