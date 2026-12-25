#!/bin/bash
# mosquitto 2.0.22 with TLS (over openssl.sh's build), and its broker and library tests.
. "$(dirname "$0")/common.sh"
tar_it () { get https://codeload.github.com/eclipse-mosquitto/mosquitto/tar.gz/refs/tags/v2.0.22 a2850bd168cd9f1baa954c30994167f9f8c54ee4966ef34738620a48f63657d5 mosquitto.tgz; }
FLAGS="WITH_TLS=yes WITH_CJSON=no WITH_DOCS=no WITH_SHARED_LIBRARIES=no WITH_STATIC_LIBRARIES=yes WITH_PLUGINS=no"
linux () { tar_it; src mosquitto.tgz "$OUT/mosquitto-linux"; native "$OUT/mosquitto-linux" "make -j$JOBS $FLAGS > make.log 2>&1" || first_errors "$OUT/mosquitto-linux/make.log"; }
wasm () {
  tar_it; src mosquitto.tgz "$OUT/mosquitto-wasm"; wasm_env_file
  # It includes netdb.h only where __linux__ is
  # said, and uses ntohl from it everywhere. Under the name Linux it links with --dynamic-list, which wasm-ld lacks. Its plugins are shared libraries, which a build with fork has none of.
  in_wasm "$OUT/mosquitto-wasm" "for d in lib client src apps; do $MAKE_WASM -C \$d -k $FLAGS UNAME=WASI CC=\"\$CC -include netdb.h\" CXX=\"\$CXX\" AR=\"\$AR\" || exit 1; done > make.log 2>&1" || first_errors "$OUT/mosquitto-wasm/make.log"
}
# Its unit tests need CUnit; the broker's and the client library's drive the programs themselves.
TESTS="make -C test/broker -k $FLAGS test; make -C test/lib -k $FLAGS test"
test_linux () { native "$OUT/mosquitto-linux" "{ $TESTS; } > test.log 2>&1"; grep -c ' PASS\|passed' "$OUT/mosquitto-linux/test.log"; grep -iE 'fail|Error [0-9]' "$OUT/mosquitto-linux/test.log" | head -30; }
test_host () {
  local root=$OUT/mosquitto-wasm
  wasm_env_file
  wrap "$root" $(wasm_programs "$root/src") $(wasm_programs "$root/client") $(wasm_programs "$root/test")
  chmod -R a+rwX "$root"
  native "$root" "PATH=$NODE_DIR:\$PATH; { $TESTS; } > test.log 2>&1"; grep -c ' PASS\|passed' "$root/test.log"; grep -iE 'fail|Error [0-9]' "$root/test.log" | head -40
}
steps "$@"
