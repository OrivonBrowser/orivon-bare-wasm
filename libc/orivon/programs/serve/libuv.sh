#!/bin/bash
# libuv 1.51.0 and its own test program, built with CMake as its README says.
NAME=libuv URL=https://codeload.github.com/libuv/libuv/tar.gz/refs/tags/v1.51.0 KIND=fork
SUM=27e55cf7083913bfb6826ca78cde9de7647cded648d35f24163f2d31bb9f51cd
. "$(dirname "$0")/lib.sh"
build () { cmake -S "$CACHE/$NAME/$1" -B "$CACHE/$NAME/$1/out" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON "${@:2}" && cmake --build "$CACHE/$NAME/$1/out" -j "$JOBS" --target uv_run_tests_a; }
linux () { unpack linux && build linux; }
host () { unpack host && wasm_env && export WASIXCC_RUN_WASM_OPT=yes && build host -DCMAKE_TOOLCHAIN_FILE="$HERE/wasix.cmake"; }
names () { sed -n 's/^TEST_DECLARE *(\([a-z0-9_]*\)).*/\1/p' "$CACHE/$NAME/linux/test/test-list.h"; }
test_linux () { cd "$CACHE/$NAME/linux" && names | JOBS=1 per_test "$CACHE/$NAME/log/linux.results" timeout -k 5 30 ./out/uv_run_tests_a; grep -c ^PASS ../log/linux.results; }
# The tests share fixed ports, so they run one at a time, as their own runner does.
# Each test finds its files under test/fixtures of the working folder. That folder is /work: at / the names the tests build
# from uv_cwd would start with two slashes, and the program could not be found beside itself.
test_host () {
  local root=$CACHE/$NAME/root; rm -rf "$root"; mkdir -p "$root/tmp" "$root/work/test" && cp -r "$CACHE/$NAME/host/test/fixtures" "$root/work/test/" && cp "$CACHE/$NAME/host/out/uv_run_tests_a" "$root/work/"
  cd "$CACHE/$NAME" && sed -n 's/^PASS //p' log/linux.results | JOBS=1 per_test log/host.results wasm 60 "$root" --cwd /work --argv0 /work/uv_run_tests_a --path /work/uv_run_tests_a "$root/work/uv_run_tests_a"
  grep -c ^PASS log/host.results
}
recipe "$@"
