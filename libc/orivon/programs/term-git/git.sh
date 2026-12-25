# git 2.51.0 and the zlib it needs, without HTTP, Perl, Python or translations. The C library's regexec has no
# REG_STARTEND, so git takes its own regex, as its Makefile offers. Everything is built, the test helper among it.
. "$(dirname "$0")/common.sh"
fetch z/zlib/zlib_1.3.dfsg+really1.3.1.orig.tar.gz 60dd315c07f616887caa029408308a018ace66e3d142726a97db164b3b8f69fb
fetch g/git/git_2.51.0.orig.tar.xz 60a7c2251cc2e588d5cd87bae567260617c6de0c22dca9cdbfc4c7d2b8990b62
build () {
  local z=$OUT/zlib-$KIND zsrc
  zsrc=$(cd "$OUT/src" && ls -d zlib-1.3* | grep -v tar | head -1)
  rm -rf "$z"; cp -r "$OUT/src/$zsrc" "$z"
  (cd "$z"; run_step configure.log ./configure --static && run_step make.log build_make libz.a)
  copy_source git "$OUT/src/git-2.51.0"
  cd "$dir"
  local args=(uname_S=Linux NO_REGEX=NeedsStartEnd NO_OPENSSL=1 NO_CURL=1 NO_EXPAT=1 NO_PERL=1 NO_TCLTK=1 NO_GETTEXT=1 NO_PYTHON=1
    NO_ICONV=1 SKIP_DASHED_BUILT_INS=1 INSTALL_SYMLINKS=1 prefix=/usr SHELL_PATH=/bin/sh CC="${CC:-cc}" AR="${AR:-ar}" CFLAGS="${CFLAGS:--O1} -I$z" LDFLAGS="-L$z")
  run_step make.log build_make "${args[@]}"
  run_step install.log make "${args[@]}" DESTDIR="$dir/install" install
}
each build "$@"
