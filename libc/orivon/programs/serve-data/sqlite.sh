#!/bin/bash
# SQLite 3.50.4 and its testfixture over Tcl 8.6.16. test-* runs each file of the veryquick set (WAL and mmap among them) in a
# process of its own. FILES=<pattern> picks some.
. "$(dirname "$0")/common.sh"
tar_sqlite () {
  get https://codeload.github.com/sqlite/sqlite/tar.gz/refs/tags/version-3.50.4 74ed9d2e5930d79564d92b838a61f943a9df01403b51f479fb64ce9aa5dca70d sqlite.tgz
  get https://codeload.github.com/tcltk/tcl/tar.gz/refs/tags/core-8-6-16 05c061cca79a17efc61ef7c1cd873227a02a7c1fdc114aa6a4ecdd33ecf167f4 tcl.tgz
}
# mmap is what SQLite turns on by itself only where __linux__ is said.
MMAP="-DSQLITE_MAX_MMAP_SIZE=0x7fff0000"
linux () {
  tar_sqlite
  if [ ! -f "$OUT/deps-linux/.tcl" ]; then
    src tcl.tgz "$OUT/tcl-linux"
    native "$OUT/tcl-linux" "cd unix && ./configure --prefix='$OUT/deps-linux' --disable-shared > configure.log 2>&1 && make -j$JOBS > make.log 2>&1 && make install > install.log 2>&1" || { first_errors "$OUT/tcl-linux/unix/make.log"; return 1; }
    touch "$OUT/deps-linux/.tcl"
  fi
  src sqlite.tgz "$OUT/sqlite-linux"
  native "$OUT/sqlite-linux" "CFLAGS='-O2 $MMAP' ./configure --with-tcl='$OUT/deps-linux/lib' > configure.log 2>&1 && make -j$JOBS sqlite3 testfixture > make.log 2>&1" || first_errors "$OUT/sqlite-linux/make.log" "$OUT/sqlite-linux/configure.log"
}
wasm () {
  tar_sqlite; wasm_env_file
  if [ "$(id -u)" = 0 ]; then chown -R orv "$OUT/deps"; fi
  if [ ! -f "$OUT/deps/.tcl" ]; then
    src tcl.tgz "$OUT/tcl-wasm"
    in_wasm "$OUT/tcl-wasm" "cd unix && tcl_cv_strtoul_unbroken=ok tcl_cv_strstr_unbroken=ok tcl_cv_strtod_unbroken=ok tcl_cv_strtod_buggy=ok ac_cv_func_memcmp_working=yes ./configure $CROSS --prefix='$OUT/deps' --disable-shared > configure.log 2>&1 && $MAKE_WASM SHLIB_CFLAGS= > make.log 2>&1 && $MAKE_WASM SHLIB_CFLAGS= install-binaries install-headers install-libraries > install.log 2>&1" ||
      { first_errors "$OUT/tcl-wasm/unix/make.log" "$OUT/tcl-wasm/unix/configure.log"; return 1; }
    touch "$OUT/deps/.tcl"
  fi
  zlib || return 1
  # SQLite turns WAL and mmap off by itself where __wasi__ is said. This header lets the system's own headers see it and takes
  # it back before SQLite does, so that SQLite builds as it does for Unix.
  printf '#include <wasi/api.h>\n#undef __wasi__\n' > "$OUT/as-unix.h"
  src sqlite.tgz "$OUT/sqlite-wasm"
  in_wasm "$OUT/sqlite-wasm" "CFLAGS='-O2 -include $OUT/as-unix.h $MMAP' ./configure $CROSS --with-tcl='$OUT/deps/lib' --with-tclsh='$OUT/deps-linux/bin/tclsh8.6' > configure.log 2>&1 && $MAKE_WASM TCL_CONFIG_SH='$OUT/deps/lib/tclConfig.sh' sqlite3 testfixture > make.log 2>&1" || first_errors "$OUT/sqlite-wasm/make.log" "$OUT/sqlite-wasm/configure.log"
}
# The files of the veryquick set, as test/permutations.test names them.
files () {
  cat > "$OUT/sqlite-linux/list.tcl" <<'END'
set testdir [file normalize test]
proc test_suite {name args} { if {$name eq "veryquick"} { array set a $args; foreach f $a(-files) {puts $f}; exit 0 } }
set all [open test/permutations.test]; set text [read $all]; close $all
eval [string range $text [string first "\nproc test_set" $text] end]
END
  (cd "$OUT/sqlite-linux" && ./testfixture list.tcl) | sed "s|^$OUT/sqlite-linux/test/||" | sort | grep -E "${FILES:-.}"
}
# P is $OUT under another name: test.sh, which makes the sandbox, sets OUT for itself.
run_linux () { local d=$P/sqlite-linux/work/${1//[.\/]/_}; rm -rf "$d"; mkdir -p "$d"; cd "$d" && timeout -k 5 300 "$P/sqlite-linux/testfixture" "$P/sqlite-linux/test/$1"; }
run_host () {
  local root=$P/sqlite-wasm; local w=$root/work/${1//[.\/]/_}; rm -rf "$w"; mkdir -p "$w" "$root/tmp"; chmod +x "$root/testfixture"
  cd "$w" && TMPDIR=$P/host-tmp HOSTRUN_ROOT=$root HOSTRUN_SECONDS=300 "$DATA/../lang2/hostrun" "$root/testfixture" "$root/test/$1"
}
test_linux () {
  export P=$OUT; export -f run_linux
  files > "$OUT/sqlite.files"; chown -R orv "$OUT/sqlite-linux" 2> /dev/null
  each "$OUT/sqlite-linux.results" bash "$ROOT/libc/test.sh" --sandbox bash -c 'run_linux "$1"' _ < "$OUT/sqlite.files"
  summary sqlite-linux
}
# Only what passes on Linux is tried here.
test_host () {
  export P=$OUT DATA SHIM; export -f run_host
  # The host writes its bundle under TMPDIR, which must be this user's own.
  mkdir -p "$OUT/host-tmp"; chown orv "$OUT/host-tmp" 2> /dev/null
  chown -R orv "$OUT/sqlite-wasm" 2> /dev/null
  sed -n 's/^PASS //p' "$OUT/sqlite-linux.results" | grep -E "${FILES:-.}" |
    awk -v done="${RESUME:+$OUT/sqlite-host.results}" 'BEGIN { while (done != "" && (getline line < done) > 0) { split(line, w, " "); seen[w[2]] = 1 } } !($0 in seen)' |
    each "$OUT/sqlite-host.results" bash "$ROOT/libc/test.sh" --sandbox bash -c 'run_host "$1"' _
  summary sqlite-host
}
summary () { echo "$1: $(grep -c ^PASS "$OUT/$1.results") pass, $(grep -c ^FAIL "$OUT/$1.results") fail"; }
steps "$@"
