#!/bin/bash
# CPython 3.13 with its extension modules as .so files, its own test files, and tests/python-mix.py: ctypes on a library of
# ours, multiprocessing with fork, subprocess with preexec_fn. No source file is changed.
#
#   bash libc/orivon/programs/forkpic/python.sh [fetch] [linux] [host] [test-linux] [test-host]
#
# PY_TESTS names the test files to run.
. "$(dirname "$0")/lib.sh"
NAME=cpython-so
URL=https://codeload.github.com/python/cpython/tar.gz/refs/tags/v3.13.18
SUM=ad6d6db52211bb22b7d1ae854ad16f958efad55f588ff81e34df41b3712b3188
ROOTFS=$CACHE/$NAME/rootfs
TESTS=${PY_TESTS:-"test_ctypes test_import test_os test_posix test_subprocess test_multiprocessing_fork.test_processes test_signal test_socket test_mmap test_fcntl test_select test_capi test_math test_json test_decimal test_struct test_array test_zlib test_csv test_pickle test_hashlib test_random test_datetime test_itertools"}

fetch_all () { fetch && get zlib https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.3.1 17e88863f3600672ab49182f217281b6fc4d3c762bde361935e436a95214d05c; }

linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./configure --without-ensurepip && make -j"$JOBS"; }

host () {
  unpack host || return 1
  ( wasm_env
    local deps=$CACHE/$NAME/deps
    if [ ! -f "$deps/lib/libz.a" ]; then
      tree zlib "$CACHE/$NAME/zlib" && (cd "$CACHE/$NAME/zlib" && CHOST=wasm32 ./configure --static --prefix="$deps" && make -j"$JOBS" libz.a && make install) || exit 1
    fi
    export CPPFLAGS=-I$deps/include LDFLAGS=-L$deps/lib ZLIB_CFLAGS=-I$deps/include ZLIB_LIBS="-L$deps/lib -lz"
    export PKG_CONFIG_LIBDIR=$deps/lib/pkgconfig:$WASIXCC_SYSROOT_PREFIX/sysroot-forkpic/lib/wasm32-wasi/pkgconfig
    export CONFIG_SITE=$HERE/../forkpic/python.site
    # multiprocessing maps memory for its children after it has started threads, which a program can do on the host only
    # if it has shared memory from the start (../../shared/STATUS.md): the function asks for that.
    mkdir -p "$deps" && echo 'void __orivon_shared_always(void) {}' > "$deps/shared.c" && $CC -c "$deps/shared.c" -o "$deps/shared.o" || exit 1
    cd "$CACHE/$NAME/host" || exit 1
    [ -f Makefile ] || ./configure --host=wasm32-unknown-linux-musl --build="$(cc -dumpmachine)" --with-build-python="$CACHE/$NAME/linux/python" \
      --without-ensurepip --prefix=/usr/local LINKFORSHARED="$deps/shared.o" LDSHARED="wasixcc -shared" BLINKFORSHARED="$deps/shared.o" LDSHARED="wasixcc -shared" CCSHARED= || exit 1
    # configure takes every wasm32 machine for one with no dlopen and links its modules in; Linux builds them as .so files.
    sed -i 's/^\*static\*$/*shared*/' Modules/Setup.stdlib
    make -j"$JOBS" && make DESTDIR="$ROOTFS" install )
}

test_linux () {
  local t=$CACHE/$NAME/linux n
  rm -rf "$CACHE/$NAME/work-linux"; mkdir -p "$CACHE/$NAME/work-linux/tmp"; cd "$CACHE/$NAME/work-linux" || return 1
  env -i PATH=/usr/bin:/bin HOME="$PWD/tmp" TMPDIR="$PWD/tmp" LANG=C timeout -k 5 300 "$t/python" "$HERE/../forkpic/tests/python-mix.py" "$(native_library)" > "$CACHE/$NAME/log/mix-linux.out" 2>&1
  echo "status $?"; cat "$CACHE/$NAME/log/mix-linux.out"
  for n in $TESTS; do
    env -i PATH=/usr/bin:/bin HOME="$PWD/tmp" TMPDIR="$PWD/tmp" LANG=C timeout -k 5 900 "$t/python" -m test -v --timeout 180 "$n" < /dev/null > "$CACHE/$NAME/log/$n.linux" 2>&1
    echo "$n: status $?, $(python3 -I "$HERE/../lang/python-count.py" "$CACHE/$NAME/log/$n.linux")"
  done
}
native_library () { cc -O1 -shared -fPIC "$HERE/../forkpic/python-lib.c" -o "$CACHE/$NAME/work-linux/mine.so" && echo "$CACHE/$NAME/work-linux/mine.so"; }

python () { # python <seconds> <args>...
  local limit=$1; shift
  wasm "$limit" "$ROOTFS" --env PATH=/usr/local/bin:/bin --env HOME=/tmp --env TMPDIR=/tmp --env LANG=C --cwd /tmp --argv0 /usr/local/bin/python3.13 "$ROOTFS/usr/local/bin/python3.13" "$@" < /dev/null
}
test_host () {
  local n
  shell "$ROOTFS"; mkdir -p "$ROOTFS/dev/shm" "$ROOTFS/etc" "$ROOTFS/mix"
  ( wasm_env; wasixcc -O1 -shared "$HERE/../forkpic/python-lib.c" -o "$ROOTFS/mix/mine.so" ) || return 1
  cp "$HERE/../forkpic/tests/python-mix.py" "$ROOTFS/mix/"
  python 300 /mix/python-mix.py /mix/mine.so > "$CACHE/$NAME/log/mix-host.out" 2>&1
  echo "status $?"; same python-mix "$CACHE/$NAME/log/mix-linux.out" "$CACHE/$NAME/log/mix-host.out"
  for n in $TESTS; do
    rm -rf "$ROOTFS/tmp"; mkdir -p "$ROOTFS/tmp"
    python 900 -m test -v --timeout 180 "$n" > "$CACHE/$NAME/log/$n.host" 2>&1
    echo "$n: status $?, $(python3 -I "$HERE/../lang/python-count.py" "$CACHE/$NAME/log/$n.host")"
  done
}
[ $# = 0 ] && set -- fetch_all linux host test-linux test-host
for step; do case $step in fetch|fetch_all) fetch_all || exit 1 ;; *) recipe "$step" || exit 1 ;; esac; done
