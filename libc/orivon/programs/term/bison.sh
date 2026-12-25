# bison 3.8.2. It writes its parsers through m4, which it starts at the path configure was given. bison-tests.sh runs what
# was built.
. "$(dirname "$0")/common.sh"
# Ubuntu's copy of the release without its non-free manual; its checksum is the one Ubuntu's .dsc publishes.
fetch b/bison/bison_3.8.2+dfsg.orig.tar.xz dff8a3c96dd34121828f62a7fa49e1f7765815b89e59f564e8d2a9e71c177be5
src=$OUT/src/bison-3.8.2
# This copy has no doc/, which "all" builds its examples from: the program and what it is generated from are asked for alone.
printf 'orivon-bison: $(foreach f,$(BUILT_SOURCES),$(if $(findstring examples/,$(f)),,$(f)))\n\t$(MAKE) src/bison\n' > "$OUT/bison.mk"
build () {
  [ $KIND = linux ] || export M4=/usr/bin/m4
  MAKE_ARGS=(-f Makefile -f "$OUT/bison.mk" orivon-bison)
  configure_make bison "$src" --disable-nls
}
each build "$@"
