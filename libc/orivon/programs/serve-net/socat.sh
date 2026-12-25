#!/bin/bash
# socat 1.8.0.3 and its test.sh, one case an address type.
NAME=socat URL=http://www.dest-unreach.org/socat/download/socat-1.8.0.3.tar.bz2 KIND=fork
SUM=01eb017361d95bb3a6941e840b59e4463a3fabf92df4154ed02b16a2ed6a0095
. "$(dirname "$0")/lib.sh"
linux () { auto_linux; }
host () { auto_host --disable-openssl --disable-readline --disable-libwrap; }
test_linux () { cd "$CACHE/$NAME/linux" && timeout -k 5 1500 ./test.sh; }
# test.sh runs wholly inside the host: what one socat listens on, the next one reaches only as a program of the same family.
# PROG_OUT names the tools of ../term/ (../guest-root.sh).
test_host () {
  local dir=$CACHE/$NAME/host root=$CACHE/$NAME/guest
  . "$HERE/../guest-root.sh" && guest_root "$root" "$dir:$dir" && guest_run "$root" ${TEST_SECONDS:-3600} "$dir" "./test.sh"
}
recipe "$@"
