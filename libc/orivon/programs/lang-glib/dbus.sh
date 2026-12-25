#!/bin/bash
# D-Bus 1.14, its library, its daemon run by an ordinary user over a Unix socket, and its own tests.
# dbus.sh linux|wasm|test-linux|test-host [test names]
. "$(dirname "$0")/common.sh"
. "$(dirname "$0")/expat.sh"
V=1.14.10 URL=$UBUNTU/d/dbus/dbus_1.14.10.orig.tar.xz SUM=ba1f21d2bd9d339da2d4aa8780c09df32fea87998b73da24f49ab9df1e36a50f
OPTS="--disable-shared --enable-static --disable-selinux --disable-apparmor --disable-systemd --disable-libaudit --disable-launchd --without-x --disable-xml-docs --disable-doxygen-docs --disable-ducktype-docs --enable-asserts --enable-embedded-tests --disable-modular-tests --with-dbus-session-bus-listen-address=unix:tmpdir=/tmp"

linux () { tree dbus-$V $URL $SUM "$OUT/dbus-linux"; own "$OUT/dbus-linux"; sandbox "$OUT/dbus-linux" sh -c "./configure $OPTS > configure.log 2>&1 && make -j$JOBS > make.log 2>&1" || first_errors "$OUT/dbus-linux/make.log" "$OUT/dbus-linux/configure.log"; }
wasm () {
  wasm_env_file; expat; tree dbus-$V $URL $SUM "$OUT/dbus-wasm"; own "$OUT/dbus-wasm"
  in_wasm "$OUT/dbus-wasm" "./configure $CROSS $OPTS --with-test-socket-dir=/tmp EXPAT_CFLAGS=-I'$OUT/deps/include' EXPAT_LIBS='-L$OUT/deps/lib -lexpat' > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1" || first_errors "$OUT/dbus-wasm/make.log" "$OUT/dbus-wasm/configure.log"
}
results () { grep -E '^# (TOTAL|PASS|FAIL|XFAIL|ERROR|SKIP)|^(PASS|FAIL|SKIP|ERROR):' "$1" | tail -60; }
test_linux () { sandbox "$OUT/dbus-linux" sh -c "make -k check > test.log 2>&1"; results "$OUT/dbus-linux/test.log"; }
# The tests in test/name-test talk to a daemon, which dbus-run-session starts for each. The daemon and its client are one
# run on the host, as they are one family of processes on Linux.
# The tests in test/name-test talk to a daemon, which dbus-run-session starts for each. The daemon and its client are one
# run on the host, as they are one family of processes on Linux. They are run one by one, because make writes the service
# files anew, and those name programs where they were built: on the host that folder is `/`.
test_host () {
  local dir=$OUT/dbus-wasm; host_env "$dir"; wasm_env_file
  local session="$HERE/hostrun $dir/tools/dbus-run-session --config-file=$dir/test/data/valid-config-files/tmp-session.conf --dbus-daemon=$dir/bus/dbus-daemon --"
  in_wasm "$dir" "export HOSTRUN_ROOT='$dir' SHIM='$SHIM'; $MAKE_WASM -k check LOG_COMPILER='$HERE/hostrun' > test.log 2>&1"
  grep -rlF "$dir/" "$dir/test/data" --include='*.service' --include='*.conf' | xargs -r sed -i "s|$dir/|/|g"
  in_wasm "$dir/test/name-test" "export HOSTRUN_ROOT='$dir' SHIM='$SHIM'; : > '$dir/test-names.log'; for t in test-pending-call-dispatch test-pending-call-timeout test-threads-init test-ids test-shutdown test-privserver-client test-pending-call-disconnected; do $session ./\$t > \$t.out 2>&1; echo \"\$t \$?\" >> '$dir/test-names.log'; done"
  results "$dir/test.log"; cat "$dir/test-names.log"
}
steps "$@"
