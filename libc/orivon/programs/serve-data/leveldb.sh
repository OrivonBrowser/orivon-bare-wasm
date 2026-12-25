#!/bin/bash
# LevelDB 1.23 and its tests (GoogleTest 1.14.0).
. "$(dirname "$0")/common.sh"
tar_it () {
  get https://codeload.github.com/google/leveldb/tar.gz/refs/tags/1.23 9a37f8a6174f09bd622bc723b55881dc541cd50747cbd08831c2a82d620f6d76 leveldb.tgz
  get https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.14.0 8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7 googletest.tgz
  get https://codeload.github.com/google/benchmark/tar.gz/refs/tags/v1.8.3 6bc180a57d23d4d9515519f92b0c83d61b05b5bab188961f36ac7b06b0d9e9ce benchmark.tgz
}
tree_it () { src leveldb.tgz "$1"; rm -rf "$1/third_party/googletest"; src googletest.tgz "$1/third_party/googletest"; rm -rf "$1/third_party/benchmark"; src benchmark.tgz "$1/third_party/benchmark"; }
FLAGS="-DCMAKE_BUILD_TYPE=Release -DLEVELDB_BUILD_BENCHMARKS=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5"
linux () { tar_it; tree_it "$OUT/leveldb-linux"; native "$OUT/leveldb-linux" "cmake -B out $FLAGS > configure.log 2>&1 && cmake --build out -j $JOBS > make.log 2>&1" || first_errors "$OUT/leveldb-linux/make.log" "$OUT/leveldb-linux/configure.log"; }
wasm () {
  tar_it; tree_it "$OUT/leveldb-wasm"; wasm_env_file
  # Google Benchmark, which the tests link, has no cycle counter for this processor; the m68k one asks the clock. A build
  # with fork has no C++ exceptions, so GoogleTest is told, and its own -fexceptions is taken back after it.
  in_wasm "$OUT/leveldb-wasm" "cmake -B out -DCMAKE_TOOLCHAIN_FILE='$DATA/../serve/wasix.cmake' $FLAGS -DCMAKE_CXX_FLAGS='-D__m68k__ -DGTEST_HAS_EXCEPTIONS=0 -fno-exceptions' > configure.log 2>&1 && WASIXCC_RUN_WASM_OPT=yes WASIXCC_COMPILER_POST_FLAGS=-fno-exceptions cmake --build out -j $JOBS -- -k > make.log 2>&1" || first_errors "$OUT/leveldb-wasm/make.log" "$OUT/leveldb-wasm/configure.log"
}
tests () { cd "$1/out" && ls -- *_test | grep -E "${FILES:-.}"; }
test_linux () {
  local t
  tests "$OUT/leveldb-linux" | while read -r t; do
    if sandbox "$OUT/leveldb-linux" timeout -k 5 900 "$OUT/leveldb-linux/out/$t" < /dev/null > "$OUT/leveldb-linux.$t.log" 2>&1; then echo "PASS $t"; else echo "FAIL $t"; fi
  done | tee "$OUT/leveldb-linux.results"
}
test_host () {
  local t root=$OUT/leveldb-wasm
  mkdir -p "$root/tmp"; chmod -R a+rwX "$root/tmp"
  tests "$root" | while read -r t; do
    if HOSTRUN_ROOT=$root HOSTRUN_SECONDS=900 TEST_TMPDIR=/tmp TMPDIR=/tmp timeout -k 5 1000 "$DATA/../lang2/hostrun" "$root/out/$t" < /dev/null > "$OUT/leveldb-host.$t.log" 2>&1; then echo "PASS $t"; else echo "FAIL $t"; fi
  done | tee "$OUT/leveldb-host.results"
}
steps "$@"
