# Sourced by the recipes of this folder: the steps of ../lang2/common.sh, with sources from GitHub and Ubuntu's archive of
# original tarballs, and a sandbox that may write the folder it is given when the recipe runs as root.
. "$(dirname "${BASH_SOURCE[0]}")/../lang2/common.sh"
UBUNTU=http://archive.ubuntu.com/ubuntu/pool/main

# own <folder>: what was laid out as root is the sandbox user's.
own () { [ "$(id -u)" != 0 ] || chown -R orv "$@"; }

# The sandbox runs as an ordinary user: what the recipe laid out as root is handed to it, and so is where libraries install.
sandbox () {
  local folder=$1; shift; mkdir -p "$folder" "$OUT/deps"
  [ "$(id -u)" != 0 ] || chown -R orv "$folder" "$OUT/deps"
  bash "$ROOT/libc/test.sh" --run "$folder" "$@"
}

# The builds with meson. Under $OUT/<name>-wasm lie src (a copy of the source), build and cross.ini, and that folder is the
# program's `/` on the host, so that a test finds its data where the build says it is.
# meson_linux <name> <source folder> <option>...
meson_linux () {
  local dir=$OUT/$1-linux src=$2; shift 2
  rm -rf "$dir"; mkdir -p "$dir/build"; cp -a "$OUT/src/$src" "$dir/src"; own "$dir"
  sandbox "$dir" sh -c "meson setup build src $* > configure.log 2>&1 && ninja -C build -j$JOBS > make.log 2>&1" || first_errors "$dir/make.log" "$dir/configure.log"
}
cross_file () { # cross_file <file>
  cat > "$1" <<END
[binaries]
c = 'wasixcc'
cpp = 'wasix++'
ar = 'llvm-ar'
ranlib = 'llvm-ranlib'
strip = 'true'
pkg-config = 'pkg-config'
exe_wrapper = '$HERE/hostrun'
[built-in options]
c_args = ['-I$OUT/deps/include', '-DPCRE2_STATIC'$(printf ", '%s'" ${C_ARGS:-} | sed "s/^, ''$//")]
# meson links without an optimisation flag, and a fork build's wasm-opt then leaves every function as asyncify made it:
# the engine takes gigabytes to compile the largest.
c_link_args = ['-L$OUT/deps/lib', '${LINK_OPT:--O1}']
cpp_link_args = ['-L$OUT/deps/lib', '${LINK_OPT:--O1}']
[properties]
needs_exe_wrapper = true
[host_machine]
system = 'linux'
cpu_family = 'wasm32'
cpu = 'wasm32'
endian = 'little'
END
}
# meson_wasm <name> <source folder> <option>...: configured without wasm-opt, built with it for fork().
meson_wasm () {
  local name=$1 src=$2; shift 2
  local dir=$OUT/$name-wasm; wasm_env_file; rm -rf "$dir"; mkdir -p "$dir/build"; cp -a "$OUT/src/$src" "$dir/src"
  cross_file "$dir/cross.ini"; host_env "$dir"; own "$dir"
  in_wasm "$dir" "export HOSTRUN_ROOT='$dir' SHIM='$SHIM' PKG_CONFIG_LIBDIR=\$PKG_CONFIG_LIBDIR:$ROOT/build/sysroots/sysroot/lib/wasm32-wasi/pkgconfig; unset CC CXX AR RANLIB NM CPPFLAGS LDFLAGS; meson setup build src --cross-file cross.ini $* > configure.log 2>&1 && WASIXCC_RUN_WASM_OPT=yes ninja -C build -k 0 -j$JOBS > make.log 2>&1" ||
    first_errors "$dir/make.log" "$dir/configure.log"
}
built_tests () {
  meson introspect --tests "$1/build" | python3 -c 'import json,os,sys
for t in json.load(sys.stdin):
    if os.path.exists(t["cmd"][0]) and not any(s.endswith((":failing", ":flaky", ":unstable")) for s in t["suite"]): print(t["suite"][0].split(":")[0] + ":" + t["name"])'
}
# meson_test <linux|wasm> <name> [meson test arguments]
meson_test () {
  local side=$1 dir=$OUT/$2-$1; shift 2
  # What did not build is left out by name, or meson runs none of them.
  [ $# != 0 ] || set -- $(built_tests "$dir")
  if [ "$side" = linux ]; then sandbox "$dir" sh -c "meson test -C build --no-rebuild --num-processes $JOBS -t 2 $* > test.log 2>&1"
  else host_env "$dir"; wasm_env_file; in_wasm "$dir" "export HOSTRUN_ROOT='$dir' SHIM='$SHIM' ${PROGRAM_ENV:-}; meson test -C build --no-rebuild --num-processes $JOBS -t 10 $* > test.log 2>&1"; fi
  grep -A12 '^Ok:' "$dir/test.log"; grep -E ' (FAIL|TIMEOUT|ERROR) ' "$dir/test.log" | sort -u | head -60
}
