# The shells beside bash, each unpatched: dash 0.5.13.5, mksh 59c and zsh 5.9 (after ncurses.sh). Their own tests are in each source folder.
#   shells.sh [linux] [wasm]
. "$(dirname "$0")/common.sh"
fetch d/dash/dash_0.5.13.5.orig.tar.gz 40090101a2a491f13e901d3d48e90414f26634628b9bfff35ff540363c227a7d
fetch http://archive.ubuntu.com/ubuntu/pool/universe/m/mksh/mksh_59c.orig.tar.gz 77ae1665a337f1c48c61d6b961db3e52119b38e58884d1c89684af31f87bc506
fetch z/zsh/zsh_5.9.orig.tar.xz 9b8d1ecedd5b5e81fbf1918e876752a7dd948e05c1a0dba10ab863842d45acd5
build () {
  local tic=$OUT/ncurses-$KIND/install dir
  configure_make dash "$OUT/src/dash-0.5.13.5"
  dir=$OUT/mksh-$KIND; rm -rf "$dir"; mkdir -p "$dir"
  # Build.sh asks the system its name, and cannot run what it builds for the host.
  (cd "$dir" && if [ "$KIND" = linux ]; then sh "$OUT/src/mksh/Build.sh" -r > make.log 2>&1
    else TARGET_OS=Linux WASIXCC_RUN_WASM_OPT=yes CC="$CC" CFLAGS="$CFLAGS" sh "$OUT/src/mksh/Build.sh" -r > make.log 2>&1; fi)
  CPPFLAGS="-I$tic/include -I$tic/include/ncursesw" LDFLAGS="-L$tic/lib" configure_make zsh "$OUT/src/zsh-5.9" --enable-multibyte --disable-gdbm --with-tcsetpgrp --disable-dynamic
}
each build "$@"
