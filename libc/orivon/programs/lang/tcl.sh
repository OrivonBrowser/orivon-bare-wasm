#!/bin/bash
# Tcl 8.6 and its own test suite. tcl.sh linux|wasm|test-linux|test-host [test files]
. "$(dirname "$0")/common.sh"
V=8.6.17

# The release's tag, whose tree is the source archive's but for the folder's name.
tcl_fetch () {
  [ -f "$OUT/src/tcl$V/unix/configure" ] && return 0
  fetch https://github.com/tcltk/tcl/archive/refs/tags/core-8-6-17.tar.gz 47029b4317e8ac1ffd2c92590162bf69c0aa77426a1ea4c74473709c4faa2502
  mv "$OUT/src/tcl-core-8-6-17" "$OUT/src/tcl$V"
}

build () { # build <kind> <prefix of the shell that runs configure> <configure arguments>
  local dir=$OUT/tcl-$1; tcl_fetch; rm -rf "$dir"; mkdir -p "$dir"; [ "$(id -u)" != 0 ] || chown -R orv "$dir" "$OUT/src/tcl$V"
  sandbox "$dir" sh -c "$2 '$OUT/src/tcl$V/unix/configure' $3 > configure.log 2>&1 && ${MAKE_ENV:-} make -k -j$JOBS binaries libraries > make.log 2>&1 && ${MAKE_ENV:-} make -k -j$JOBS tcltest BUILD_DLTEST= > tcltest.log 2>&1" ||
    { grep -m8 -E 'error:|undefined symbol|\*\*\*' "$dir/make.log" "$dir/configure.log" "$dir/tcltest.log" | cut -c1-200; return 1; }
}

linux () { build linux "" --disable-shared; }

wasm () {
  wasm_env_file
  MAKE_ENV="WASIXCC_RUN_WASM_OPT=yes" build wasm ". '$OUT/wasm-env.sh' &&" "--host=wasm32-unknown-linux-musl --build=$(cc -dumpmachine) --disable-shared --prefix=/usr/local"
  local root=$OUT/tcl-wasm/root
  mkdir -p "$root/usr/local/bin" "$root/tmp" "$root/usr/local/lib"
  cp "$OUT/tcl-wasm/tcltest" "$OUT/tcl-wasm/tclsh" "$root/usr/local/bin/"
  cp -a "$OUT/src/tcl$V/library" "$root/usr/local/lib/tcl8.6"; cp -a "$OUT/src/tcl$V/tests" "$root/tests"
}

test_linux () {
  local dir=$OUT/tcl-linux; rm -rf "$dir/tests"; cp -a "$OUT/src/tcl$V/tests" "$dir/tests"
  sandbox "$dir/tests" sh -c "TCL_LIBRARY='$OUT/src/tcl$V/library' timeout -k 5 1200 '$dir/tcltest' all.tcl $*" > "$dir/test.log" 2>&1; echo "status $?"; grep -E '^all.tcl:|^Test files|^Files with|^Tests ' "$dir/test.log" | tail -8
}

test_host () {
  local dir=$OUT/tcl-wasm
  : "${SHIM:?SHIM names a checkout of orivon-shim}"
  timeout -k 5 1500 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$dir/root" --env HOME=/tmp --env PATH=/usr/local/bin:/bin --env TMPDIR=/tmp --env LANG=C --env TCL_LIBRARY=/usr/local/lib/tcl8.6 --cwd /tests \
    --argv0 /usr/local/bin/tcltest "$dir/root/usr/local/bin/tcltest" all.tcl "$@" < /dev/null > "$dir/test.log" 2>&1; echo "status $?"; grep -E '^all.tcl:|^Test files|^Files with|^Tests |FAILED' "$dir/test.log" | tail -30 | cut -c1-200
}

step=${1:?tcl.sh linux|wasm|test-linux|test-host}; shift
case $step in linux) linux ;; wasm) wasm ;; test-linux) set +e; test_linux "$@" ;; test-host) set +e; test_host "$@" ;; *) exit 64 ;; esac
