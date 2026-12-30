#!/bin/bash
# CPython 3.13 and its own test files. python.sh linux|libraries|wasm|shared|forkpic|test-linux|test-host [all | test_name...]
# The build with our library is the one with fork, so its extension modules are linked in. The libraries its modules use are
# built for it first (`libraries`).
. "$(dirname "$0")/common.sh"
V=3.13.18
SRC=$OUT/src/Python-$V
TESTS="test_os test_posix test_signal test_subprocess test_socket test_mmap test_shutil test_multiprocessing_fork test_pty test_readline test_time test_zoneinfo test_locale test_ssl test_sqlite3 test_lzma test_bz2 test_ctypes"

python_fetch () { [ -f "$SRC/configure" ] || fetch https://www.python.org/ftp/python/$V/Python-$V.tar.xz abb0102e6d4ae027509bcb82327d9dd85515b44a3ba8ad538cfc5e9847029f68; }

linux () {
  python_fetch
  local dir=$OUT/python-linux; mkdir -p "$dir"
  sandbox "$dir" sh -c "'$SRC/configure' --without-ensurepip > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || { grep -m8 -E 'error|\*\*\*' "$dir/make.log" "$dir/configure.log"; return 1; }
}

# Ubuntu keeps each release's sources byte for byte, and the checksum is what is trusted.
MIRROR=${MIRROR:-http://archive.ubuntu.com/ubuntu/pool/main}

library () { # library <file in $OUT/deps/lib> <folder of the source> <command run there, with our compiler>
  [ -f "$OUT/deps/lib/$1" ] && return 0
  local dir=$OUT/lib-${1%.a}; rm -rf "$dir"; cp -a "$OUT/src/$2" "$dir"
  mkdir -p "$OUT/deps/include" "$OUT/deps/lib/pkgconfig"
  [ "$(id -u)" != 0 ] || chown -R orv "$dir" "$OUT/deps"   # as root the sandbox builds as orv
  sandbox "$dir" sh -c ". '$OUT/wasm-env.sh' && export WASIXCC_RUN_WASM_OPT=yes && $3" > "$dir/build.log" 2>&1 ||
    { echo "$1: not built ($dir/build.log)"; grep -m5 -E 'error:|\*\*\*' "$dir/build.log" | cut -c1-200; return 1; }
}

libraries () {
  wasm_env_file
  fetch https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
  library libz.a zlib-1.3.1 "CHOST=wasm32 ./configure --static --prefix='$OUT/deps' && make -j$JOBS libz.a && make install"
  fetch "$MIRROR/x/xz-utils/xz-utils_5.8.1.orig.tar.xz" 0b54f79df85912504de0b14aec7971e3f964491af1812d83447005807513cd9e
  library liblzma.a xz-5.8.1 "./configure --host=wasm32-unknown-linux-musl --build=$(cc -dumpmachine) --prefix='$OUT/deps' --disable-shared --disable-xz --disable-xzdec --disable-lzmadec --disable-lzmainfo --disable-scripts --disable-doc && make -j$JOBS && make install"
  fetch "$MIRROR/b/bzip2/bzip2_1.0.8.orig.tar.gz" ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269
  library libbz2.a bzip2-1.0.8 "make -j$JOBS CC=wasixcc AR=llvm-ar RANLIB=llvm-ranlib libbz2.a && cp libbz2.a '$OUT/deps/lib/' && cp bzlib.h '$OUT/deps/include/'"
  fetch https://codeload.github.com/sqlite/sqlite/tar.gz/refs/tags/version-3.50.4 74ed9d2e5930d79564d92b838a61f943a9df01403b51f479fb64ce9aa5dca70d
  library libsqlite3.a sqlite-version-3.50.4 "./configure --host=wasm32-unknown-linux-musl --build=$(cc -dumpmachine) --disable-tcl && make -j$JOBS sqlite3.c && wasixcc -O2 -DSQLITE_THREADSAFE=1 -DSQLITE_ENABLE_MATH_FUNCTIONS -c sqlite3.c && llvm-ar rcs '$OUT/deps/lib/libsqlite3.a' sqlite3.o && cp sqlite3.h sqlite3ext.h '$OUT/deps/include/'"
  # Its Configure has no name for this system: linux-generic32 is what a 32-bit Linux takes. The certificates are those a tab has, in /etc/ssl.
  fetch https://github.com/openssl/openssl/releases/download/openssl-3.5.2/openssl-3.5.2.tar.gz c53a47e5e441c930c3928cf7bf6fb00e5d129b630e0aa873b08258656e7345ec
  library libssl.a openssl-3.5.2 "./Configure linux-generic32 no-shared no-docs no-tests no-asm no-afalgeng --prefix='$OUT/deps' --openssldir=/etc/ssl --libdir=lib && make -j$JOBS build_libs && make install_dev"
  terminal_libraries
}

# ncurses and readline, by the recipes of the terminal programs.
terminal_libraries () {
  [ -f "$OUT/deps/lib/libreadline.a" ] && return 0
  local term=$OUT/term
  PROG_OUT=$term bash "$ROOT/libc/orivon/programs/term/ncurses.sh" wasm
  PROG_OUT=$term bash "$ROOT/libc/orivon/programs/term/readline.sh" wasm
  mkdir -p "$OUT/deps"; cp -a "$term/ncurses-wasm/install/include" "$term/ncurses-wasm/install/lib" "$term/readline-wasm/install/include" "$term/readline-wasm/install/lib" "$OUT/deps/"
}

sqlite () {
  [ -f "$OUT/deps/lib/libsqlite3.a" ] && return 0
  fetch https://codeload.github.com/sqlite/sqlite/tar.gz/refs/tags/version-3.50.4 74ed9d2e5930d79564d92b838a61f943a9df01403b51f479fb64ce9aa5dca70d
  local dir=$OUT/sqlite-wasm; rm -rf "$dir"; mkdir -p "$dir" "$OUT/deps/lib" "$OUT/deps/include"
  tar xf "$OUT/dl/version-3.50.4" -C "$dir" --strip-components=1
  [ "$(id -u)" != 0 ] || chown -R orv "$dir" "$OUT/deps"
  sandbox "$dir" sh -c "./configure --disable-tcl > configure.log 2>&1 && make sqlite3.c > make.log 2>&1 && . '$OUT/wasm-env.sh' && WASIXCC_RUN_WASM_OPT=yes \$CC -O2 -c sqlite3.c && \$AR rcs '$OUT/deps/lib/libsqlite3.a' sqlite3.o && cp sqlite3.h sqlite3ext.h '$OUT/deps/include/'"
}

wasm () {
  python_fetch; wasm_env_file; libraries
  local dir=$OUT/python-wasm; mkdir -p "$dir"
  sandbox "$dir" sh -c ". '$OUT/wasm-env.sh' && { [ -f Makefile ] || LIBFFI_CFLAGS=' ' LIBFFI_LIBS=-lffi '$SRC/configure' --host=wasm32-unknown-linux-musl --build=\$(cc -dumpmachine) --with-build-python='$OUT/python-linux/python' --without-ensurepip --prefix=/usr/local > configure.log 2>&1; } && WASIXCC_RUN_WASM_OPT=yes make -k -j$JOBS > make.log 2>&1 && WASIXCC_RUN_WASM_OPT=yes make DESTDIR='$dir/root' install > install.log 2>&1" ||
    { grep -m8 -E 'error:|undefined symbol|\*\*\*' "$dir/make.log" "$dir/configure.log" | cut -c1-200; return 1; }
  mkdir -p "$dir/root/tmp" "$dir/root/dev/shm" "$dir/root/etc"
}

# The two builds that load extension modules when they run. `shared` has exceptions, as C++ extensions need, and so no
# fork: forkpty and subprocess are left out. `forkpic` has fork and loads extensions in C only. python-wheel.sh builds wheels
# for the one WHEEL_KIND names.
loading () { # loading <folder> <WASIXCC_WASM_EXCEPTIONS> <more configure arguments...>
  python_fetch; wasm_env_file
  local dir=$OUT/$1 deps=$OUT/deps-$1 eh=$2 link="-Xlinker -export-dynamic"; shift 2
  # A C program that loads C++ extensions gives them the C++ library: all of it, and exported, as no libstdc++.so is there.
  [ "$eh" != yes ] || link="$link -Wl,--whole-archive,-lc++,-lc++abi,-lunwind,--no-whole-archive"
  local kind="export WASIXCC_PIC=yes WASIXCC_WASM_EXCEPTIONS=$eh"
  mkdir -p "$dir"
  if [ ! -f "$deps/lib/libz.a" ]; then
    fetch https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
    rm -rf "$dir-zlib"; cp -a "$OUT/src/zlib-1.3.1" "$dir-zlib"; mkdir -p "$deps"
    [ "$(id -u)" != 0 ] || chown -R orv "$dir-zlib" "$deps"
    sandbox "$dir-zlib" sh -c ". '$OUT/wasm-env.sh' && $kind && CHOST=wasm32 ./configure --static --prefix='$deps' && make -j$JOBS libz.a && make install" > "$dir/zlib.log" 2>&1
  fi
  sandbox "$dir" sh -c ". '$OUT/wasm-env.sh' && $kind WASIXCC_RUN_WASM_OPT=yes CPPFLAGS='-I$deps/include -D__linux__' LDFLAGS='-L$deps/lib' PKG_CONFIG_LIBDIR='$deps/lib/pkgconfig' && { [ -f Makefile ] || '$SRC/configure' --host=wasm32-unknown-linux-musl --build=\$(cc -dumpmachine) --with-build-python='$OUT/python-linux/python' --without-ensurepip --prefix=/usr/local $* > configure.log 2>&1; } && rm -f python && make -k -j$JOBS LINKFORSHARED='$link' > make.log 2>&1 && make LINKFORSHARED='$link' DESTDIR='$dir/root' install > install.log 2>&1" ||
    { grep -m8 -E 'error:|undefined symbol|\*\*\*' "$dir/make.log" "$dir/configure.log" | cut -c1-200; return 1; }
  mkdir -p "$dir/root/tmp" "$dir/root/dev/shm" "$dir/root/etc"
}
shared () { loading python-shared yes ac_cv_func_forkpty=no ac_cv_lib_util_forkpty=no ac_cv_lib_bsd_forkpty=no py_cv_module__posixsubprocess=n/a; }
# config.site leaves CPython's test modules that are only shared objects out of the other builds; this one loads them.
forkpic () { loading python-forkpic no py_cv_module__ctypes_test=yes py_cv_module__testimportmultiple=yes py_cv_module__testmultiphase=yes py_cv_module__testsinglephase=yes py_cv_module_xxlimited=yes py_cv_module_xxlimited_35=yes; }

# One log a test file, so that one that hangs or dies costs only its own. BUILD=python-forkpic runs that build on the host. PAR files run at once, each with folders of its
# own. `all` names every test file CPython lists.
files () { if [ "${1:-}" = all ]; then sandbox "$OUT/python-test/list" "$OUT/python-linux/python" -m test --list-tests; else printf '%s\n' ${@:-$TESTS}; fi; }

linux_one () {
  local dir=$OUT/python-test/linux t=$1
  sandbox "$dir/work/$t" timeout -k 5 "${LIMIT:-600}" "$OUT/python-linux/python" -m test -v --timeout 120 "$t" > "$dir/$t.log" 2>&1
  echo "$t: status $?, $(python3 -I "$HERE/python-count.py" "$dir/$t.log")"
  rm -rf "$dir/work/$t"
}

host_one () {
  local build=${BUILD:-python-wasm} t=$1
  local dir=$OUT/python-test/host${BUILD:+-$BUILD} root=$OUT/$build/root
  rm -rf "$root/tmp/$t"; mkdir -p "$root/tmp/$t"
  timeout -k 5 "${LIMIT:-900}" node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$root" --env HOME=/tmp/$t --env PATH=/usr/local/bin:/usr/bin:/bin --env TMPDIR=/tmp/$t --env LANG=C --cwd /tmp/$t \
    --argv0 /usr/local/bin/python3.13 "$root/usr/local/bin/python3.13" -m test -v --timeout "${TIMEOUT:-600}" "$t" < /dev/null > "$dir/$t.log" 2>&1
  echo "$t: status $?, $(python3 -I "$HERE/python-count.py" "$dir/$t.log")"
  rm -rf "$root/tmp/$t"
}

each () { # each <linux_one|host_one> <test_name...>
  local one=$1; shift
  export OUT HERE ROOT SHIM LIMIT TIMEOUT BUILD; export -f "$one" sandbox
  files "$@" | xargs -r -P "${PAR:-1}" -I{} bash -c "$one {}"
}

test_linux () { mkdir -p "$OUT/python-test/linux/work"; each linux_one "$@"; }

test_host () {
  : "${SHIM:?SHIM names a checkout of orivon-shim}"
  mkdir -p "$OUT/python-test/host${BUILD:+-$BUILD}"; each host_one "$@"
}

step=${1:?python.sh linux|libraries|wasm|shared|forkpic|test-linux|test-host}; shift
case $step in linux) linux ;; wasm) wasm ;; libraries) libraries ;; shared) shared ;; forkpic) forkpic ;; test-linux) set +e; test_linux "$@" ;; test-host) set +e; test_host "$@" ;; *) exit 64 ;; esac
