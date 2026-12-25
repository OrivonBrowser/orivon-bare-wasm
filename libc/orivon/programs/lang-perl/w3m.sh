#!/bin/bash
# w3m 0.5.3, a browser in a terminal, on the same collector as Guile. w3m.sh linux|wasm|test-linux|test-host
# It is built without TLS; the tests render pages from files and from BusyBox's httpd on localhost.
# Its interactive search calls a function through a pointer of another type, so it is started with ORIVON_CALL_CASTS=1.
. "$(dirname "$0")/../lang2/common.sh"
MINE=$ROOT/libc/orivon/programs/lang-perl
. "$MINE/bdwgc.sh"
POOL=http://archive.ubuntu.com/ubuntu/pool/main
URL=$POOL/w/w3m/w3m_0.5.3+git20230121.orig.tar.xz SUM=974d1095a47f1976150a792fe9c5a44cc821c02b6bdd714a37a098386250e03a DIR=w3m-0.5.3+git20230121
NCURSES_SUM=b37baafa436e7133bb12a185cb8f60e1599b1947e9f0181c76f3190acf28b6eb
OPTS="--without-ssl --disable-image --disable-mouse --disable-nls --with-editor=vi --with-mailer=mail"

deps () {
  export WASIXCC_WASM_OPT_FLAGS=--spill-pointers
  bdwgc
  dep ncurses ncurses-6.5-20250216 $POOL/n/ncurses/ncurses_6.5+20250216.orig.tar.gz $NCURSES_SUM --without-ada --without-cxx-binding --without-manpages --without-tests --without-progs --without-debug --disable-db-install --enable-overwrite --without-shared --with-fallbacks=xterm,xterm-256color,vt100,linux,ansi,dumb --with-build-cc=cc --disable-stripping
  ln -sf libncursesw.a "$OUT/deps/lib/libncurses.a"
}
linux () { tree $DIR $URL $SUM "$OUT/w3m-linux"; sandbox "$OUT/w3m-linux" sh -c "./configure $OPTS > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/w3m-linux/make.log" "$OUT/w3m-linux/configure.log"; }
wasm () {
  wasm_env_file; deps; tree $DIR $URL $SUM "$OUT/w3m-wasm"
  # The collector's warning callback takes const char there; w3m's takes char, which clang refuses without the flag.
  # w3m has globals of its own named as ncurses' LINES and COLS, which a shared libncurses lets it have.
  # mktable writes a source file during the build, so it is this computer's, from the Linux build.
  in_wasm "$OUT/w3m-wasm" "export WASIXCC_WASM_OPT_FLAGS=--spill-pointers ac_cv_func_setpgrp_void=yes; ./configure $CROSS $OPTS --with-gc='$OUT/deps' CFLAGS='-O2 -Wno-incompatible-function-pointer-types' LDFLAGS=\"\$LDFLAGS -Wl,--allow-multiple-definition\" > configure.log 2>&1 && cp '$OUT/w3m-linux/mktable' . && $MAKE_WASM -o mktable -o mktable.o > make.log 2>&1" ||
    first_errors "$OUT/w3m-wasm/make.log" "$OUT/w3m-wasm/configure.log"
}
# The same pages rendered by both, from files and over HTTP; what differs is printed.
pages () { # pages <folder of the build>
  local dir=$1; rm -rf "$dir/www"; mkdir -p "$dir/www" "$dir/tmp" "$dir/home"; cp "$dir"/doc/*.html "$dir/www/" 2> /dev/null
  cp "$MINE/tests/page.html" "$MINE/w3m-pages.sh" "$dir/www/"; own "$dir"
}
test_linux () {
  local dir=$OUT/w3m-linux; pages "$dir"
  sandbox "$dir/www" sh -c "HOME=$dir/home W3M='$dir/w3m' HTTPD='busybox httpd' timeout -k 5 200 sh w3m-pages.sh" > "$dir/pages.log" 2>&1; echo "status $?"; wc -l < "$dir/pages.log"
}
test_host () {
  local dir=$OUT/w3m-wasm bb=$ROOT/build/programs/busybox/host/busybox applet; pages "$dir"
  mkdir -p "$dir/bin"; for applet in sh httpd sleep kill cat; do cp "$bb" "$dir/bin/$applet"; done; cp "$dir/w3m" "$dir/bin/w3m"; own "$dir"
  host_env "$dir"
  sandbox "$dir/www" sh -c "export ORIVON_CALL_CASTS=1 HOSTRUN_ROOT='$dir' SHIM='$SHIM' HOSTRUN_NODE=$(command -v node) HOSTRUN_SECONDS=200 HOME=/home W3M=w3m HTTPD=httpd PATH=/bin:\$PATH; cd '$dir/www' && '$HERE/hostrun' '$dir/bin/sh' w3m-pages.sh" > "$dir/pages.log" 2>&1; echo "status $?"; wc -l < "$dir/pages.log"
  diff "$OUT/w3m-linux/pages.log" "$dir/pages.log" | head -40
}
case ${1:-} in deps) wasm_env_file; deps; exit ;; esac
steps "$@"
