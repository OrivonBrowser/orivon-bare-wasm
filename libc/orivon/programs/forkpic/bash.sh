#!/bin/bash
# bash 5.3 with `enable -f`: its own loadable builtins, each loaded into the shell, run, run again in a subshell and removed.
# tests/loadables.sh is run by Linux's bash with its builtins and by ours with ours, and both must print the same.
#
#   bash libc/orivon/programs/forkpic/bash.sh [fetch] [linux] [host] [test-linux] [test-host]
. "$(dirname "$0")/lib.sh"
NAME=bash-loadables
URL=http://archive.ubuntu.com/ubuntu/pool/main/b/bash/bash_5.3.orig.tar.xz
SUM=a70de6bb41f5e192534a5a1836b1d7fad9a8d4818a6e1506d70f38441552c17a
ROOTFS=$CACHE/$NAME/rootfs
LOADABLES="basename csv cut dirname dsv fdflags finfo head id ln logname mkdir mkfifo mktemp pathchk printenv push realpath rm rmdir seq setpgid sleep stat strftime sync tee tty uname unlink whoami"

linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./configure --without-bash-malloc && make -j"$JOBS" && make -j"$JOBS" -C examples/loadables; }
host () {
  unpack host || return 1
  ( wasm_env; export CONFIG_SITE=$HERE/../term/config.site CFLAGS=-O2; cd "$CACHE/$NAME/host" || exit 1
    [ -f config.status ] || ./configure --host=wasm32-unknown-linux-musl --build="$(cc -dumpmachine)" --without-bash-malloc --disable-readline || exit 1
    make -j"$JOBS" && make -j"$JOBS" -C examples/loadables )
}
# script <output> <bash> <folder of the loadables> <command...>
test_linux () {
  local t=$CACHE/$NAME/linux; rm -rf "$CACHE/$NAME/work-linux"; mkdir -p "$CACHE/$NAME/work-linux"
  cd "$CACHE/$NAME/work-linux" && env -i PATH=/usr/bin:/bin HOME=/tmp LANG=C TZ=UTC0 timeout -k 5 120 "$t/bash" "$HERE/../forkpic/tests/loadables.sh" "$t/examples/loadables" $LOADABLES > "$CACHE/$NAME/log/linux.out" 2>&1
  echo "status $?"; cat "$CACHE/$NAME/log/linux.out"
}
test_host () {
  local t=$CACHE/$NAME/host n
  rm -rf "$ROOTFS"; shell "$ROOTFS"; mkdir -p "$ROOTFS/loadables" "$ROOTFS/work"
  for n in $LOADABLES truefalse; do cp "$t/examples/loadables/$n" "$ROOTFS/loadables/" || return 1; done
  cp "$t/bash" "$ROOTFS/bin/bash"; cp "$HERE/../forkpic/tests/loadables.sh" "$ROOTFS/"
  wasm 120 "$ROOTFS" --env PATH=/bin --env HOME=/tmp --env LANG=C --env TZ=UTC0 --cwd /work --argv0 bash "$ROOTFS/bin/bash" /loadables.sh /loadables $LOADABLES > "$CACHE/$NAME/log/host.out" 2>&1
  echo "status $?"; same loadables "$CACHE/$NAME/log/linux.out" "$CACHE/$NAME/log/host.out"
}
recipe "$@"
