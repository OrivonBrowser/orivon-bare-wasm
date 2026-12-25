#!/bin/bash
# Perl 5.40 and its own test suite. perl.sh linux|wasm|test-linux|test-host [test file under t/...]
# Configure runs each of its checks on the host (wcc), and builds with the Perl this computer built as its host Perl.
. "$(dirname "$0")/../lang2/common.sh"
MINE=$ROOT/libc/orivon/programs/lang-perl
V=5.40.3

perl_fetch () { fetch https://www.cpan.org/src/5.0/perl-$V.tar.gz 4c155b4e6160682b38919b55ac319081b898db11857cf18a7d9ffed2648ccaff; }

linux () {
  local dir=$OUT/perl-linux; perl_fetch; rm -rf "$dir"; cp -a "$OUT/src/perl-$V" "$dir"; own "$dir"
  sandbox "$dir" sh -c "sh Configure -des -Dusethreads -Dprefix=$dir/install > configure.log 2>&1 && make -j$JOBS test_prep > make.log 2>&1" || { grep -m8 -E 'error|\*\*\*' "$dir/make.log"; return 1; }
}

wasm () {
  local dir=$OUT/perl-wasm; perl_fetch; wasm_env_file; rm -rf "$dir"; cp -a "$OUT/src/perl-$V" "$dir"; own "$dir"
  : "${SHIM:?SHIM names a checkout of orivon-shim}"
  sandbox "$dir" sh -c ". '$OUT/wasm-env.sh' && unset CC CXX CPPFLAGS LDFLAGS CONFIG_SITE && export SHIM='$SHIM' WCC_ROOT='$dir' WASIXCC_RUN_WASM_OPT=yes && sh Configure -des -Dusethreads -Dprefix=/usr/local -Dcc='$HERE/wcc' -Dld='$HERE/wcc' -Dar=llvm-ar -Dranlib=llvm-ranlib -Dnm=llvm-nm -Uusenm -Uusedl -Dsysroot='$ROOT/build/sysroots/sysroot' -Dlibs='-lm' -Dhostperl='$OUT/perl-linux/miniperl' > configure.log 2>&1 && make -j$JOBS test_prep > make.log 2>&1" ||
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

# The files of the Linux run under these folders, ten to a TEST, $JOBS at a time; or the files given. One line a file in
# results.txt: what a run of TEST says about it.
AREAS='^(base|comp|cmd|run|io|op|re|uni|mro|opbasic)/|^\.\./(lib/|ext/(POSIX|Fcntl|Errno|File-Glob|Sys-Hostname|FileCache|I18N-Langinfo|PerlIO)|dist/(IO|threads|threads-shared|Thread-Queue|Thread-Semaphore|PathTools|Time-HiRes|Data-Dumper|Storable)/|cpan/(Socket|IPC-SysV|IPC-Cmd|File-Temp|IO-Socket-IP|Sys-Syslog|Time-HiRes|Digest-SHA|Scalar-List-Utils)/)'
test_host () {
  test_tree
  local root=$OUT/perl-wasm/root logs=$OUT/perl-wasm/logs
  if [ $# = 0 ]; then
    set -- $(sed -nE 's/^([^ ]+\.t) \.+.*/\1/p' "$OUT/perl-linux/test.log" | grep -E "$AREAS" | sort)
  fi
  rm -rf "$logs"; mkdir -p "$logs"; own "$OUT/perl-wasm"
  # The sandbox closes stdin, so the list is a file.
  printf '%s\n' "$@" > "$logs/list"
  sandbox "$root/t" sh -c "export HOSTRUN='$HERE/hostrun' HOSTRUN_ROOT='$root' SHIM='$SHIM' PERL_SKIP_TTY_TEST=1; xargs -n 10 -P $JOBS sh -c 'bash \"$MINE/perl-batch.sh\" \"$logs/\$\$.log\" \"\$@\"' batch < '$logs/list'"
  cat "$logs"/*.log | grep -E '^[^ #]+ \.\.\.+ *[^ ]' > "$OUT/perl-wasm/results.txt"
  echo "files $# ok $(grep -cE '\.\.\. *(ok|skipped)' "$OUT/perl-wasm/results.txt") not $(grep -vcE '\.\.\. *(ok|skipped)' "$OUT/perl-wasm/results.txt")"
}

step=${1:?perl.sh linux|wasm|test-linux|test-host}; shift
case $step in linux) linux ;; wasm) wasm ;; test-linux) set +e; test_linux ;; test-host) set +e; test_host "$@" ;; *) exit 64 ;; esac
