# Sourced by the recipes of this folder. A recipe fetches a program's pinned source and builds it twice, with no patch of its
# own: with this computer's compiler under $OUT/<name>-linux, and with our C library (the build with fork) under
# $OUT/<name>-wasm. Needs scripts/env.sh sourced and libc/dev.sh eh fork run. PROG_OUT and JOBS may be set.
#   recipe.sh [linux] [wasm] [test-linux] [test-host]     builds, or runs the program's own tests
# Nothing a source brings is run on this computer outside the sandbox of libc/test.sh: configure and make run in it too.
set -eu
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)
HERE=$ROOT/libc/orivon/programs/lang2
OUT=${PROG_OUT:-$ROOT/build/programs-lang2}
JOBS=${JOBS:-2}
mkdir -p "$OUT/src" "$OUT/dl" "$OUT/deps"
[ "$(id -u)" != 0 ] || chown orv "$OUT/deps"

fetch () { # fetch <url> <sha256> [file name]: unpacked under $OUT/src, once
  local file=$OUT/dl/${3:-${1##*/}}
  [ -f "$file" ] || { curl -sSfL --connect-timeout 20 --max-time 900 -o "$file.part" "$1" && mv "$file.part" "$file"; }
  echo "$2  $file" | sha256sum -c - > /dev/null
  [ -f "$file.unpacked" ] || { tar xf "$file" -C "$OUT/src" && touch "$file.unpacked"; }
}

# sandbox <folder> <command>...: the sandbox of test.sh, started in the folder.
# The host needs the node on this PATH, which the sandbox's own does not have.
sandbox () { local folder=$1; shift; mkdir -p "$folder"; TEST_ENV="HOSTRUN_NODE=$(command -v node) ${TEST_ENV:-}" bash "$ROOT/libc/test.sh" --run "$folder" "$@"; }

# Writes $OUT/wasm-env.sh, sourced inside the sandbox by a build with our library. configure runs without wasm-opt (its link
# tests call functions by the wrong type, which wasm-opt cannot read) and make with it, for fork().
wasm_env_file () {
  # The toolchain the caller names, with its linker (scripts/wasm-ld), else the one llvm-ar is of.
  local llvm=${WASIXCC_LLVM_LOCATION:-}; [ -n "$llvm" ] || llvm=$(dirname "$(dirname "$(readlink -f "$(command -v llvm-ar)")")")
  mkdir -p "$OUT/llvm/bin" && ln -sfn "$llvm"/bin/* "$OUT/llvm/bin/" && ln -sfn "$HERE/wasm-ld" "$OUT/llvm/bin/wasm-ld"
  [ ! -d "$llvm/lib" ] || ln -sfn "$llvm/lib" "$OUT/llvm/lib"
  cat > "$OUT/wasm-env.sh" <<END
export PATH="$HERE/bin:$PATH"
export BW_TOOLS="${BW_TOOLS:-}" WASI_SDK_PATH="${WASI_SDK_PATH:-}" REAL_LLVM="$llvm" WASIXCC_LLVM_LOCATION="$OUT/llvm"
export WASIXCC_SYSROOT_PREFIX="$ROOT/build/sysroots" WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=no
export CC=wasixcc CXX=wasix++ AR=llvm-ar RANLIB=llvm-ranlib NM=llvm-nm CPPFLAGS="-I$OUT/deps/include" LDFLAGS="-L$OUT/deps/lib"
export PKG_CONFIG_LIBDIR="$OUT/deps/lib/pkgconfig" PKG_CONFIG_PATH=
export CONFIG_SITE="$HERE/config.site"
$(env | sed -n 's/^\(WASIXCC_[A-Z_]*\|BINARYEN[A-Z_]*\)=\(.*\)/export \1="\2"/p' | grep -v -E 'WASIXCC_(SYSROOT_PREFIX|WASM_EXCEPTIONS|PIC|RUN_WASM_OPT|LLVM_LOCATION)=')
END
}

# Run as `recipe.sh [fetch] [linux] [wasm] [test-linux] [test-host]`: the functions of those names (fetch calls `fetched`), each
# step given, in order. A build that fails ends the recipe; the recipe ends with a failed test step's status. Words after a test
# step that name no step are its arguments. Anything else ends with 64.
is_step () { case $1 in fetch|linux|wasm|test-linux|test-host) return 0 ;; esac; return 1; }
steps () {
  local step status=0 args
  [ $# != 0 ] || { echo "steps: fetch|linux|wasm|test-linux|test-host" >&2; exit 64; }
  while [ $# != 0 ]; do
    step=$1; shift; args=()
    is_step "$step" || { echo "unknown step $step" >&2; exit 64; }
    while [ $# != 0 ] && ! is_step "$1"; do args+=("$1"); shift; done
    case $step in
      test-linux) (set +e; test_linux ${args[@]+"${args[@]}"}) || status=$? ;;
      test-host) (set +e; test_host ${args[@]+"${args[@]}"}) || status=$? ;;
      *) [ ${#args[@]} = 0 ] || { echo "unknown step ${args[0]}" >&2; exit 64; }
         # Not in a condition, which would turn `set -e` off inside the step.
         if [ "$step" = fetch ]; then fetched; else "$step"; fi
         status=$?; [ $status = 0 ] || exit $status ;;
    esac
  done
  return $status
}
# The sandbox runs as an ordinary user, who has to own what it builds in.
own () { [ "$(id -u)" != 0 ] || chown -R orv "$@"; }
# tree <folder in the archive> <url> <sha256> <to>: a fresh tree to build in.
tree () { fetch "$2" "$3"; rm -rf "$4"; cp -a "$OUT/src/$1" "$4"; own "$4"; }
# Autoconf's arguments for a build with our library.
CROSS="--host=wasm32-unknown-linux-musl --build=$(cc -dumpmachine) --prefix=/usr/local"
# in_wasm <folder> <command line>: runs in the sandbox with the compiler of our library named. configure makes no wasm-opt
# pass (its link tests call functions by the wrong type, which wasm-opt cannot read); make runs it, for fork().
in_wasm () { local dir=$1; shift; sandbox "$dir" sh -c ". '$OUT/wasm-env.sh' && $*"; }
MAKE_WASM="WASIXCC_RUN_WASM_OPT=yes make -j$JOBS"
host_env () { export SHIM HOSTRUN_ROOT=$1; }
# on_host <root> <seconds> <command>: the command in the sandbox of <root>, where $HOSTRUN runs a program on the host, seeing
# <root> as `/`. The sandbox starts with an environment of its own, so what hostrun needs is named here.
on_host () {
  local root=$1 seconds=$2; shift 2
  sandbox "$root" sh -c "export PATH='$(dirname "$(command -v node)")':\$PATH HOSTRUN_ROOT='$root' SHIM='$SHIM' HOSTRUN_SECONDS=$seconds HOSTRUN='$HERE/hostrun'; $*"
}
# first_errors <log>...: what stopped a build.
first_errors () { grep -h -m12 -E 'error:|undefined symbol|\*\*\*|^configure: error' "$@" 2> /dev/null | cut -c1-220; return 1; }

# A library a program needs, built static with our library into $OUT/deps: dep <name> <folder> <url> <sha256> [configure args]
dep () {
  local name=$1 folder=$2 url=$3 sum=$4; shift 4
  [ -f "$OUT/deps/.$name" ] && return 0
  mkdir -p "$OUT/deps"; own "$OUT/deps"; wasm_env_file; tree "$folder" "$url" "$sum" "$OUT/dep-$name"
  in_wasm "$OUT/dep-$name" "./configure $CROSS --prefix='$OUT/deps' --enable-static --disable-shared $* > configure.log 2>&1 && $MAKE_WASM > make.log 2>&1 && make install > install.log 2>&1" ||
    { first_errors "$OUT/dep-$name/make.log" "$OUT/dep-$name/configure.log"; return 1; }
  touch "$OUT/deps/.$name"; rm -rf "$OUT/dep-$name"
}
zlib () {
  [ -f "$OUT/deps/.zlib" ] && return 0
  mkdir -p "$OUT/deps"; own "$OUT/deps"; wasm_env_file; tree zlib-1.3.1 https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23 "$OUT/dep-zlib"
  in_wasm "$OUT/dep-zlib" "CHOST=wasm32 ./configure --static --prefix='$OUT/deps' > configure.log 2>&1 && make -j$JOBS libz.a > make.log 2>&1 && make install > install.log 2>&1" && touch "$OUT/deps/.zlib" && rm -rf "$OUT/dep-zlib"
}
# The host runs in the sandbox with these: <root> is what a program sees as /.
host_env () { export SHIM HOSTRUN_ROOT=$1; }
