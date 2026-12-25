#!/bin/bash
# HAProxy 2.8.5 built for its plainest target, and its reg-tests under VTest (built for this computer).
. "$(dirname "$0")/common.sh"
tar_it () {
  get http://archive.ubuntu.com/ubuntu/pool/main/h/haproxy/haproxy_2.8.5.orig.tar.gz 3f5459c5a58e0b343a32eaef7ed5bed9d3fc29d8aa9e14b36c92c969fc2a60d9 haproxy.tar.gz
  get https://codeload.github.com/vtest/VTest2/tar.gz/628623a81cee3f296c2bb116442692ee9690d872 6066a9bdd40af3386ba26817f44882cae7eedbdffde31acf616fa3fa7e50ed39 vtest.tgz
}
linux () {
  tar_it; src haproxy.tar.gz "$OUT/haproxy-linux"; native "$OUT/haproxy-linux" "make -j$JOBS TARGET=generic > make.log 2>&1" || first_errors "$OUT/haproxy-linux/make.log"
  src vtest.tgz "$OUT/vtest"; native "$OUT/vtest" "awk -f src/gensequences src/sequences > src/teken_state.h && python3 -u src/huffman_gen.py src/tbl/vhp_huffman.h > src/vtc_h2_dectbl.h && cc -O1 -pthread -D_GNU_SOURCE -I. -Isrc -Ilib src/*.c lib/*.c -o vtest -lm -lz -lpcre2-8 > make.log 2>&1" || first_errors "$OUT/vtest/make.log"
}
wasm () {
  tar_it; src haproxy.tar.gz "$OUT/haproxy-wasm"; wasm_env_file
  # It notes its callers for its own diagnostics, which this compiler cannot tell: they read as none.
  echo '#define __builtin_return_address(level) ((void*)0)' > "$OUT/no-return-address.h"
  in_wasm "$OUT/haproxy-wasm" "$MAKE_WASM -k TARGET=generic CC=\"\$CC\" LD=\"\$CC\" DEFINE='-include $OUT/no-return-address.h' > make.log 2>&1" || first_errors "$OUT/haproxy-wasm/make.log"
}
# run_tests <tree> <TMPDIR>: a Unix socket's path has room for under a hundred bytes, so TMPDIR is short.
run_tests () {
  mkdir -p "$2"; chmod a+rwX "$2"
  # A program here is slower to start than VTest's few seconds allow for on a loaded machine.
  printf '#!/bin/sh\nexec %s -t 60 "$@"\n' "$OUT/vtest/vtest" > "$OUT/vtest/vtest-patient"; chmod a+rx "$OUT/vtest/vtest-patient"
  native "$1" "PATH=$NODE_DIR:\$PATH TMPDIR=$2 HOSTRUN_SECONDS=200 HAPROXY_PROGRAM=$1/haproxy VTEST_PROGRAM=$OUT/vtest/vtest-patient timeout -k 5 3000 make reg-tests TARGET=generic -- --j $JOBS > test.log 2>&1"
  grep -E 'tests? (failed|passed|skipped)|TEST .* FAILED' "$1/test.log" | tail -50
}
test_linux () { run_tests "$OUT/haproxy-linux" /tmp/hap-linux; }
test_host () { local root=$OUT/haproxy-wasm; wrap "$root" "$root/haproxy"; chmod -R a+rwX "$root"; run_tests "$root" "$root/tmp"; }
steps "$@"
