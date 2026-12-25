#!/bin/bash
# Perl 5.40 with every XS module a .so file (List::Util, Socket, POSIX, SDBM_File, XS::APItest and the rest), and DBI from
# its own release, each by its own tests. Configure runs each of its checks on the host (../lang/wcc) and builds with the Perl
# this computer built as its host Perl. No source file is changed.
#
#   bash libc/orivon/programs/forkpic/perl.sh [fetch] [linux] [host] [test-linux] [test-host]
#
# PERL_TESTS names test files under t/.
. "$(dirname "$0")/lib.sh"
NAME=perl-xs
URL=https://codeload.github.com/Perl/perl5/tar.gz/refs/tags/v5.40.3
SUM=ac76155b03f9a3ac6b6e201586722b59a1177880b119cf179a7fd60d91ded62a
TESTS=${PERL_TESTS:-"op/fork.t op/exec.t io/pipe.t io/open.t ../ext/DynaLoader/t/DynaLoader.t ../ext/POSIX/t/*.t ../cpan/Socket/t/*.t ../cpan/Scalar-List-Utils/t/*.t ../ext/SDBM_File/t/*.t ../ext/Fcntl/t/*.t ../ext/XS-APItest/t/*.t ../dist/threads/t/*.t ../dist/IO/t/*.t ../cpan/Digest-SHA/t/*.t ../cpan/Data-Dumper/t/*.t ../dist/Storable/t/*.t"}
DBI_URL=https://codeload.github.com/perl5-dbi/dbi/tar.gz/refs/tags/1.646
DBI_SUM=27ea0e5dbe3aa457f943341b7d2310198e88a8ead38cd1b6e7890b846eb717f6

fetch_all () { fetch && get dbi $DBI_URL $DBI_SUM; }

linux () {
  unpack linux && tree dbi "$CACHE/$NAME/linux/cpan/DBI" && cd "$CACHE/$NAME/linux" && sh Configure -des -Dprefix="$CACHE/$NAME/install-linux" && make -j"$JOBS" test_prep
}
host () {
  unpack host && { [ -d "$CACHE/$NAME/host/cpan/DBI" ] || tree dbi "$CACHE/$NAME/host/cpan/DBI"; } || return 1
  ( wasm_env; export WCC_ROOT=$CACHE/$NAME/host SHIM; cd "$WCC_ROOT" || exit 1
    unset CC CXX CONFIG_SITE AR RANLIB NM
    local wcc=$HERE/../lang/wcc
    [ -f config.sh ] || sh Configure -des -Dprefix=/usr/local -Dcc="$wcc" -Dld="$wcc" -Dar=llvm-ar -Dranlib=llvm-ranlib -Dnm=llvm-nm -Uusenm \
      -Dusrinc="$WASIXCC_SYSROOT_PREFIX/sysroot-forkpic/include" -Dincpth="$WASIXCC_SYSROOT_PREFIX/sysroot-forkpic/include" -Dsysroot=/nowhere -Ud_dirnamlen -Accflags=-D_GNU_SOURCE -Dusedl=define -Ddlsrc=dl_dlopen.xs -Dso=so -Ddlext=so -Dcccdlflags=' ' -Dccdlflags=-Wl,-pie -Dlddlflags=-shared -Dlibs='-lm -ldl' \
      -Dhostperl="$CACHE/$NAME/linux/miniperl" || exit 1
    export PERL_USE_UNSAFE_INC=1
    make -j"$JOBS" test_prep || make -j"$JOBS" test_prep || make -j"$JOBS" test_prep )
}
dbi_tests () { echo t/01basics.t t/02dbidrv.t t/03handle.t t/04mods.t t/10examp.t t/14utf8.t t/30subclass.t t/50dbm_simple.t; }

test_linux () {
  cd "$CACHE/$NAME/linux/t" || return 1
  local f; for f in $TESTS; do echo "$f"; done | while read -r f; do
    env -i PATH=/usr/bin:/bin HOME=/tmp TMPDIR="$CACHE/$NAME/log" LANG=C timeout -k 5 300 ./perl -I../lib TEST $f < /dev/null 2>&1 | grep -E '^t?/?.*\.\.\.|^Failed|^All|^# Failed' | head -40
  done > "$CACHE/$NAME/log/linux.out"
  (cd "$CACHE/$NAME/linux/cpan/DBI" && for f in $(dbi_tests); do echo "$f $(timeout -k 5 300 ../../perl -I../../lib "$f" < /dev/null 2>&1 | grep -cE '^ok ') ok, $(timeout -k 5 300 ../../perl -I../../lib "$f" < /dev/null 2>&1 | grep -cE '^not ok ') not ok"; done) >> "$CACHE/$NAME/log/linux.out"
  cat "$CACHE/$NAME/log/linux.out"
}

# The built tree as the host's "/": every script wcc wrote is replaced by the program it runs.
host_tree () {
  local root=$CACHE/$NAME/rootfs f
  [ -d "$root" ] && return 0
  cp -a "$CACHE/$NAME/host" "$root"
  find "$root" -name '*.wasm' | while read -r f; do [ -f "${f%.wasm}" ] && mv "$f" "${f%.wasm}"; done
  # A link of the build tree is a link of this computer's disk, which the program's folder does not follow: a copy stands.
  find "$root" -type l | while read -r f; do [ -f "$f" ] && cp -L "$f" "$f.copy" && mv "$f.copy" "$f"; done
  shell "$root"; mkdir -p "$root/usr/bin"
}
on_host () { # on_host <folder under the root> <args of perl>...
  local root=$CACHE/$NAME/rootfs cwd=$1; shift
  wasm 300 "$root" --env PATH=/usr/bin:/bin --env HOME=/tmp --env TMPDIR=/tmp --env LANG=C --cwd "$cwd" --argv0 /perl "$root/perl" "$@" < /dev/null 2>&1
}
test_host () {
  host_tree || return 1
  local f
  # The list is expanded where the tests are.
  (cd "$CACHE/$NAME/rootfs/t" && for f in $TESTS; do echo "$f"; done) | while read -r f; do
    on_host /t -I../lib TEST "$f" | grep -E '^t?/?.*\.\.\.|^Failed|^All|^# Failed' | head -40
  done > "$CACHE/$NAME/log/host.out"
  for f in $(dbi_tests); do
    local out; out=$(on_host /cpan/DBI -I../../lib "$f")
    echo "$f $(grep -cE '^ok ' <<< "$out") ok, $(grep -cE '^not ok ' <<< "$out") not ok"
  done >> "$CACHE/$NAME/log/host.out"
  diff "$CACHE/$NAME/log/linux.out" "$CACHE/$NAME/log/host.out"; echo "diff $?"
}
[ $# = 0 ] && set -- fetch_all linux host test-linux test-host
for step; do case $step in fetch|fetch_all) fetch_all || exit 1 ;; *) recipe "$step" || exit 1 ;; esac; done
