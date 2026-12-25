#!/bin/bash
# busybox-tests.sh [applet...]: BusyBox's own testsuite, on this computer's Linux in the sandbox of libc/test.sh and then on
# the host, where the applets and the shell that runs the tests are BusyBox too. After busybox.sh fetch linux host.
# Prints "FAIL name" for a test that passes on Linux and not here, and the count.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../../.." && pwd)
: "${SHIM:?SHIM names a checkout of orivon-shim}"
CACHE=${PROGRAMS_CACHE:-$ROOT/build/programs}
work=$CACHE/busybox-tests
rm -rf "$work"; mkdir -p "$work/linux/b" "$work/host/b" "$work/host/bin" "$work/host/tmp" "$work/host/etc" "$work/host/root"
for side in linux host; do
  cp "$CACHE/busybox/$side/busybox" "$CACHE/busybox/$side/.config" "$work/$side/b/"
  cp -r "$CACHE/busybox/linux/testsuite" "$CACHE/busybox/linux/scripts" "$work/$side/b/"
done
cp "$CACHE/busybox/host/busybox" "$work/host/bin/sh"; cp "$CACHE/busybox/host/busybox" "$work/host/bin/busybox"
[ "$(id -u)" != 0 ] || chown -R orv "$work"
# bc's tests of the parsing and printing of numbers push three million lines through a pipe a line at a time, which takes the
# host a quarter of an hour each, so bc runs on its own after the rest.
[ $# -gt 0 ] || set -- $(cd "$work/linux/b/testsuite" && { ls *.tests | sed 's/\.tests$//'; ls -d */ | tr -d /; } | sort -u | grep -v -x bc) bc
: > "$work/linux.log"; : > "$work/host.log"
run () { # run <host seconds> applet...
  local limit=$1; shift
  # testing.sh writes with an echo that reads escapes, which the /bin/sh its .tests files name may not have.
  TEST_ENV="PATH=/usr/bin:/bin bindir=$work/linux/b ECHO=/bin/echo" timeout -k 5 900 bash "$ROOT/libc/test.sh" --run "$work/linux" \
    sh -c "cd b/testsuite && sh ./runtest $*" < /dev/null >> "$work/linux.log" 2>&1
  # A few applets to a run: one that never ends takes no other's results with it.
  while [ $# -gt 0 ]; do
    timeout -k 5 $limit node --experimental-wasm-exnref "$SHIM/scripts/wasix-run.mjs" --dir "$work/host" --env PATH=/bin --env bindir=/b --env ECHO=echo \
      --env HOME=/root --env TMPDIR=/tmp --env USER=user --cwd /b/testsuite --argv0 sh "$work/host/bin/sh" ./runtest "${@:1:12}" < /dev/null >> "$work/host.log" 2>&1
    shift $(($# < 12 ? $# : 12))
  done
}
rest=(); bc=; for a; do [ $a = bc ] && bc=bc || rest+=($a); done
[ ${#rest[@]} = 0 ] || run 900 "${rest[@]}"
[ -z "$bc" ] || run 2700 bc
sed -n 's/^PASS: //p' "$work/linux.log" | sort > "$work/linux.passed"
sed -n 's/^PASS: //p' "$work/host.log" | sort > "$work/host.passed"
comm -23 "$work/linux.passed" "$work/host.passed" | sed 's/^/FAIL /'
echo "RESULT busybox testsuite: $(comm -12 "$work/linux.passed" "$work/host.passed" | wc -l) of $(wc -l < "$work/linux.passed") that pass on Linux pass on the host"
