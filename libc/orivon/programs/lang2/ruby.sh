#!/bin/bash
# Ruby 3.4 and its own tests. ruby.sh linux|wasm|test-linux|test-host [make targets or test files]
# Ruby's collector reads the stacks for pointers. A WebAssembly local is not on a stack, so wasm-opt moves them there
# (--spill-pointers), as any program with a conservative collector needs; wasixcc runs it before --asyncify.
. "$(dirname "$0")/common.sh"
# The source of the tag, so it takes autoconf, bison and a ruby of this computer (BASERUBY) to make the generated files.
V=3.4.7 URL=https://codeload.github.com/ruby/ruby/tar.gz/refs/tags/v3_4_7 SUM=f9fda6d128d834fc218e1b0d9a7a128bb06317e46be4774f455406a0ac64cca6
BASERUBY=${BASERUBY:-$(command -v ruby)}
source_tree () { fetch "$URL" $SUM ruby_3_4_7.tar.gz; rm -rf "$1"; cp -a "$OUT/src/ruby-3_4_7" "$1"; own "$1"; sandbox "$1" sh -c "./autogen.sh > autogen.log 2>&1"; }
OPTS="--disable-install-doc --disable-shared --with-static-linked-ext --disable-yjit --disable-rjit --with-out-ext=-test-/*"

linux () { source_tree "$OUT/ruby-linux"; sandbox "$OUT/ruby-linux" sh -c "./configure $OPTS --with-baseruby='$BASERUBY' > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/ruby-linux/make.log"; }
wasm () {
  wasm_env_file; zlib; source_tree "$OUT/ruby-wasm"
  # Ruby takes __wasm__ to mean a WASI system without setjmp, fibers or a stack to scan, and brings its own. Ours has
  # them as Linux does, and no header of the library asks for the macro, so it is compiled as for any other machine.
  # A Ractor's stack would move from one thread to another, which no stack of WebAssembly can: each Ractor has a thread of its own.
  in_wasm "$OUT/ruby-wasm" "export CPPFLAGS=\"-I$OUT/deps/include -U__wasm__ -DUSE_MN_THREADS=0\" WASIXCC_WASM_OPT_FLAGS=--spill-pointers PKG_CONFIG_LIBDIR=\$PKG_CONFIG_LIBDIR:$ROOT/build/sysroots/sysroot/lib/wasm32-wasi/pkgconfig; ./configure $CROSS $OPTS --with-baseruby='$BASERUBY' > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1" ||
    first_errors "$OUT/ruby-wasm/make.log" "$OUT/ruby-wasm/configure.log"
}
# make test-all on these, and bootstraptest.
TESTS="test/ruby/test_{array,hash,string,integer,proc,exception,thread,fiber,process,io,file,dir,signal,marshal,gc,time,pack}.rb test/socket test/zlib test/fiddle test/test_pty.rb"
# Each test file by itself, so that one that hangs or takes the interpreter down does not hide the others: one line a file.
each_test () {
  cat > "$1/each-test.sh" <<'END'
ruby=$1 limit=$2; shift 2; mkdir -p test-logs
for f in $(for a; do if [ -d "$a" ]; then find "$a" -name 'test_*.rb' | sort; else echo "$a"; fi; done); do
  log=test-logs/$(echo "$f" | tr / -).log
  timeout -k 5 "$limit" $ruby tool/test/runner.rb --ruby="$ruby" --excludes-dir=test/excludes -v "$f" > "$log" 2>&1
  echo "$f: exit $? $(grep -E '^[0-9]+ tests, ' "$log" | tail -1)"
done
END
}
files () { local dir=$1; shift; (cd "$dir" && eval echo "${*:-$TESTS}"); }
test_linux () {
  local dir=$OUT/ruby-linux; each_test "$dir"
  # Tests start the interpreter again, and without RUBY they take the one installed on this computer.
  printf '#!/bin/sh\nexec %s/ruby -I%s/lib -I%s -I%s/.ext/common -I%s/.ext/x86_64-linux "$@"\n' "$dir" "$dir" "$dir" "$dir" "$dir" > "$dir/ruby-run"; chmod +x "$dir/ruby-run"
  sandbox "$dir" sh -c "make btest > btest.log 2>&1; RUBY='$dir/ruby-run' bash each-test.sh '$dir/ruby-run' 200 $(files "$dir" "$@") > test-all.log 2>&1"
  tail -3 "$dir/btest.log"; cat "$dir/test-all.log"
}
test_host () {
  local dir=$OUT/ruby-wasm; each_test "$dir"
  cp "$dir/ruby" "$dir/ruby.wasm"
  # Tests start the interpreter again by name, so the name is a script the host reads.
  printf '#!/bin/sh\nexec /ruby.wasm -I/lib -I/ -I/.ext/common "$@"\n' > "$dir/ruby-run"; chmod +x "$dir/ruby-run"
  # Where RbConfig says the interpreter is installed.
  mkdir -p "$dir/usr/local/bin"; cp "$dir/ruby-run" "$dir/usr/local/bin/ruby"; own "$dir/usr"
  local f; : > "$dir/test-all.log"
  for f in $(files "$dir" "$@"); do
    for f in $(cd "$dir" && [ -d "$f" ] && find "$f" -name 'test_*.rb' | sort || echo "$f"); do
      mkdir -p "$dir/test-logs"; own "$dir/test-logs"; local log=test-logs/$(echo "$f" | tr / -).log
      on_host "$dir" "${RUBY_SECONDS:-200}" "\$HOSTRUN '$dir/ruby.wasm' -I'$dir/lib' -I'$dir/' -I'$dir/.ext/common' /tool/test/runner.rb --ruby=/ruby-run --excludes-dir=/test/excludes -v '/$f' > $log 2>&1"
      echo "$f: exit $? $(grep -E '^[0-9]+ tests, ' "$dir/$log" | tail -1)" >> "$dir/test-all.log"
    done
  done
  cat "$dir/test-all.log"
}
steps "$@"
