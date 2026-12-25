# git 2.51.3 and the zlib it needs, without HTTP, Perl, Python or translations. The C library's regexec has no
# REG_STARTEND, so git takes its own regex, as its Makefile offers.
. "$(dirname "$0")/common.sh"
fetch https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
fetch https://mirrors.edge.kernel.org/pub/software/scm/git/git-2.51.3.tar.xz 8e6ff1adf702c26e75de1846498d00575ff7e9919305b38b4e27c5514062b13d
build () {
  local dir=$OUT/git-$KIND z=$OUT/zlib-$KIND
  rm -rf "$dir" "$z"; cp -r "$OUT/src/git-2.51.3" "$dir"; cp -r "$OUT/src/zlib-1.3.1" "$z"
  (cd "$z"; ./configure --static > configure.log 2>&1 && build_make libz.a > make.log 2>&1) || { echo "$KIND zlib: not built"; exit 1; }
  (cd "$dir"
   build_make uname_S=Linux NO_REGEX=NeedsStartEnd NO_OPENSSL=1 NO_CURL=1 NO_EXPAT=1 NO_PERL=1 NO_TCLTK=1 NO_GETTEXT=1 NO_PYTHON=1 NO_ICONV=1 \
     CC="${CC:-cc}" AR="${AR:-ar}" CFLAGS="${CFLAGS:--O1} -I$z" LDFLAGS="-L$z" git > make.log 2>&1 ||
     { echo "$KIND git: not built"; grep -m8 -E 'error:|undefined symbol|\*\*\*' make.log | cut -c1-200; exit 1; })
}
each build "$@"
