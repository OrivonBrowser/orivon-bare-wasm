#!/bin/bash
# SQLite 3.50.4: its shell, and every file of test/ with its testfixture over the Tcl of tcl.sh, one file at a time.
NAME=sqlite URL=https://codeload.github.com/sqlite/sqlite/tar.gz/refs/tags/version-3.50.4 KIND=fork
SUM=74ed9d2e5930d79564d92b838a61f943a9df01403b51f479fb64ce9aa5dca70d
. "$(dirname "$0")/lib.sh"
linux () { unpack linux && cd "$CACHE/$NAME/linux" && ./configure && make -j "$JOBS" testfixture; }
# The Tcl built for the host cannot run while make does: this computer's tclsh writes the sources.
host () {
  unpack host && wasm_env && cd "$CACHE/$NAME/host" && ./configure --host=wasm32-unknown-linux-musl --with-tcl="$WASM_DEPS/lib" --disable-shared CPPFLAGS="-I$WASM_DEPS/include" LDFLAGS="-L$WASM_DEPS/lib" &&
    make -j "$JOBS" testfixture TCLLIBDIR="$WASM_DEPS/lib/sqlite3" TCLSH_CMD="$(command -v tclsh)"
}
# What runs other files of test/ is left out.
files () { ls "$CACHE/$NAME/linux/test"/*.test | sed 's,.*/,,' | grep -vxE '(all|extraquick|full|mallocAll|memleak|permutations|quick|soak|veryquick|async|fuzz_common)\.test'; }
prepare () { local root=$CACHE/$NAME/root-$1; rm -rf "$root"; mkdir -p "$root/w" "$root/tmp"; cp -r "$CACHE/$NAME/$1/test" "$root/test"; cp -r "$CACHE/$NAME/$1/ext" "$root/ext"; cp "$CACHE/$NAME/$1/testfixture" "$root/testfixture"; echo "$root"; }
test_linux () {
  export root; root=$(prepare linux)
  files | xargs -P "$JOBS" -I{} bash -c 'f=$1; d=$root/w/${f%.test}; mkdir -p "$d"; cd "$d" && if timeout -k 5 120 "$root/testfixture" "$root/test/$f" > log 2>&1 < /dev/null; then echo "PASS $f"; else echo "FAIL $f $?"; fi' run {} > "$CACHE/$NAME/log/linux.results"
  echo "RESULT $(grep -c ^PASS "$CACHE/$NAME/log/linux.results") of $(wc -l < "$CACHE/$NAME/log/linux.results")"
}
test_host () {
  export root; root=$(prepare host)
  sed -n 's/^PASS //p' "$CACHE/$NAME/log/linux.results" | grep -E "${TESTS:-.}" | xargs -P "$JOBS" -I{} bash -c 'f=$1; mkdir -p "$root/w/${f%.test}"; if wasm 300 "$root" --cwd "/w/${f%.test}" --env HOME=/tmp --argv0 /testfixture --path /testfixture "$root/testfixture" "/test/$f" > "$root/w/${f%.test}/log" 2>&1 < /dev/null; then echo "PASS $f"; else echo "FAIL $f $?"; fi' run {} > "$CACHE/$NAME/log/host.results"
  echo "RESULT $(grep -c ^PASS "$CACHE/$NAME/log/host.results") of $(wc -l < "$CACHE/$NAME/log/host.results")"
}
recipe "$@"
