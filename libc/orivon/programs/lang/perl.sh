#!/bin/bash
# Perl 5.40 and its own test suite. perl.sh linux|wasm|test-linux|test-host [test file under t/...]
# Configure runs each of its checks on the host (wcc), and builds with the Perl this computer built as its host Perl.
. "$(dirname "$0")/common.sh"
V=5.40.3

perl_fetch () { fetch https://www.cpan.org/src/5.0/perl-$V.tar.gz 4c155b4e6160682b38919b55ac319081b898db11857cf18a7d9ffed2648ccaff; }

linux () {
  local dir=$OUT/perl-linux; perl_fetch; rm -rf "$dir"; cp -a "$OUT/src/perl-$V" "$dir"
  sandbox "$dir" sh -c "sh Configure -des -Dprefix=$dir/install > configure.log 2>&1 && make -j$JOBS test_prep > make.log 2>&1" || { grep -m8 -E 'error|\*\*\*' "$dir/make.log"; return 1; }
}

wasm () {
  local dir=$OUT/perl-wasm; perl_fetch; wasm_env_file; rm -rf "$dir"; cp -a "$OUT/src/perl-$V" "$dir"
  : "${SHIM:?SHIM names a checkout of orivon-shim}"
  sandbox "$dir" sh -c ". '$OUT/wasm-env.sh' && unset CC CXX CPPFLAGS LDFLAGS CONFIG_SITE && export SHIM='$SHIM' WCC_ROOT='$dir' WASIXCC_RUN_WASM_OPT=yes && sh Configure -des -Dprefix=/usr/local -Dcc='$HERE/wcc' -Dld='$HERE/wcc' -Dar=llvm-ar -Dranlib=llvm-ranlib -Dnm=llvm-nm -Uusenm -Uusedl -Dlibs='-lm' -Dhostperl='$OUT/perl-linux/perl' > configure.log 2>&1 && make -j$JOBS test_prep > make.log 2>&1" ||
    { grep -m8 -E 'error:|undefined symbol|\*\*\*' "$dir/make.log" "$dir/configure.log" | cut -c1-200; return 1; }
}

test_linux () {
  local dir=$OUT/perl-linux
  sandbox "$dir" sh -c "TEST_JOBS=$JOBS make test_harness" > "$dir/test.log" 2>&1; echo "status $?"; tail -15 "$dir/test.log"
}

# The tree the host runs: the built one, with every script of wcc replaced by the program it runs.
test_tree () {
  local root=$OUT/perl-wasm/root f
  [ -d "$root" ] && return 0
  cp -a "$OUT/perl-wasm" "$OUT/perl-root"; mv "$OUT/perl-root" "$root"
  find "$root" -name '*.wasm' | while read -r f; do [ -f "${f%.wasm}" ] && mv "$f" "${f%.wasm}"; done
  mkdir -p "$root/tmp"
}

test_host () {
  test_tree
  local root=$OUT/perl-wasm/root
  timeout -k 5 3000 node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$root" --env HOME=/tmp --env PATH=/usr/bin:/bin --env TMPDIR=/tmp --env LANG=C --cwd /t \
    --argv0 /perl "$root/perl" -I../lib TEST "$@" < /dev/null > "$OUT/perl-wasm/test.log" 2>&1; echo "status $?"; grep -v '\.\.\. *ok *$' "$OUT/perl-wasm/test.log" | tail -60 | cut -c1-200
}

step=${1:?perl.sh linux|wasm|test-linux|test-host}; shift
case $step in linux) linux ;; wasm) wasm ;; test-linux) set +e; test_linux ;; test-host) set +e; test_host "$@" ;; *) exit 64 ;; esac
