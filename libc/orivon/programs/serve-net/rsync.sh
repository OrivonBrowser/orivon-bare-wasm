#!/bin/bash
# rsync 3.4.1, its test suite, and a daemon copied from over a socket.
NAME=rsync URL=https://github.com/RsyncProject/rsync/archive/refs/tags/v3.4.1.tar.gz KIND=fork
SUM=7dbda2c6b863cd309ffda85c19f0e8754e5cec049b6f860783f8a0ad20c1a503
. "$(dirname "$0")/lib.sh"
FLAGS="--disable-openssl --disable-xxhash --disable-zstd --disable-lz4 --disable-md2man --with-included-popt --with-included-zlib"
# The tag's archive has no configure.sh yet: the release archive is made this way.
generate () { unpack $1 && cd "$CACHE/$NAME/$1" && { [ -f configure.sh ] || { aclocal -I m4 && autoconf -o configure.sh && autoheader && touch config.h.in; }; }; }
linux () { generate linux && auto_linux $FLAGS && make -j "$JOBS" tls getgroups getfsdev testrun trimslash t_unsafe wildtest; }
host () { generate host && auto_host $FLAGS && make -k -j "$JOBS" tls getgroups getfsdev testrun trimslash t_unsafe wildtest; }
test_linux () { cd "$CACHE/$NAME/linux" && timeout -k 5 1200 make check; }
# Its suite runs wholly inside the host: its own shell, testrun and the tools it calls are WebAssembly. PROG_OUT names the
# tools of ../term/ (../guest-root.sh).
test_host () {
  local dir=$CACHE/$NAME/host root=$CACHE/$NAME/guest
  . "$HERE/../guest-root.sh" && rm -rf "$dir/testtmp" && guest_root "$root" "$dir:$dir" &&
    guest_run "$root" ${TEST_SECONDS:-3000} "$dir" "rsync_bin=$dir/rsync srcdir=$dir TOOLDIR=$dir TESTRUN_TIMEOUT=600 sh ./runtests.sh"
}
recipe "$@"
