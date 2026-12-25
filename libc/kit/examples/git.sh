# git 2.51.0 without HTTP, Perl, Python or translations: a Makefile project, so the tools are named to make.
export ORIVON_BUILD=fork
. "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
bash "$(dirname "${BASH_SOURCE[0]}")/zlib.sh"
fetch git $ubuntu/g/git/git_2.51.0.orig.tar.xz 60a7c2251cc2e588d5cd87bae567260617c6de0c22dca9cdbfc4c7d2b8990b62
# The C library's regexec has no REG_STARTEND: git takes its own, as its Makefile offers.
make -C git -j "$JOBS" uname_S=Linux NO_REGEX=NeedsStartEnd NO_OPENSSL=1 NO_CURL=1 NO_EXPAT=1 NO_PERL=1 NO_TCLTK=1 NO_GETTEXT=1 NO_PYTHON=1 \
	NO_ICONV=1 SKIP_DASHED_BUILT_INS=1 INSTALL_SYMLINKS=1 prefix=/usr SHELL_PATH=/bin/sh CC=orivon-cc AR=orivon-ar CFLAGS="-O2 -I$ORIVON_PREFIX/include" LDFLAGS="-L$ORIVON_PREFIX/lib"
