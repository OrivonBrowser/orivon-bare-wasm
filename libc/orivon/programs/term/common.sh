# Sourced by the recipes of this folder. A recipe fetches a program's pinned source and builds it twice, with no patch of its
# own: with this computer's compiler under $OUT/<name>-linux, and with our C library (the build with fork) under
# $OUT/<name>-wasm. Needs scripts/env.sh sourced and libc/dev.sh eh fork run. PROG_OUT and JOBS may be set.
#   recipe.sh [linux] [wasm]     both by default
set -eu
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)
HERE=$ROOT/libc/orivon/programs/term
OUT=${PROG_OUT:-$ROOT/build/programs}
JOBS=${JOBS:-2}
mkdir -p "$OUT/src"
MAKE_ARGS=()
FETCH_SKIP=()
MIRROR=${MIRROR:-http://archive.ubuntu.com/ubuntu/pool/main}
fetch () { # fetch <pool path or url> <sha256>: unpacked under $OUT/src, once
  local file=$OUT/src/$(basename "$1") url=$1
  case $url in http*) ;; *) url=$MIRROR/$url ;; esac
  # The GNU server is often out of reach; a mirror holds the same files, and the checksum is what is trusted.
  [ -f "$file" ] || for url in "${url/https:\/\/ftp.gnu.org/${GNU_MIRROR:-https://mirrors.kernel.org}}" "$url"; do
    curl -sSfL --connect-timeout 20 --max-time 600 -o "$file.part" "$url" && { mv "$file.part" "$file"; break; }
  done
  echo "$2  $file" | sha256sum -c - > /dev/null
  # FETCH_SKIP: tar --exclude arguments, for the parts of a source that no build or test here reads.
  [ -f "$file.unpacked" ] || { tar xf "$file" -C "$OUT/src" ${FETCH_SKIP[@]+"${FETCH_SKIP[@]}"} && touch "$file.unpacked"; }
}
# The environment of a build with our library. configure runs without wasm-opt (its link tests call functions by the wrong
# type, which wasm-opt cannot read) and make with it, for fork().
wasm_env () {
  # The toolchain, with the wasm-ld of this folder (it says why).
  export REAL_LLVM=${REAL_LLVM:-$(dirname "$(dirname "$(readlink -f "$(command -v llvm-ar)")")")}
  mkdir -p "$OUT/llvm/bin" && ln -sfn "$REAL_LLVM"/bin/* "$OUT/llvm/bin/" && ln -sfn "$HERE/wasm-ld" "$OUT/llvm/bin/wasm-ld"
  [ ! -d "$REAL_LLVM/lib" ] || ln -sfn "$REAL_LLVM/lib" "$OUT/llvm/lib"
  export WASIXCC_LLVM_LOCATION=$OUT/llvm
  export WASIXCC_SYSROOT_PREFIX=$ROOT/build/sysroots WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=no
  export CC=wasixcc CXX=wasix++ AR=llvm-ar RANLIB=llvm-ranlib NM=llvm-nm CFLAGS="-O1 -w -D_GNU_SOURCE"
  export CONFIG_SITE=$HERE/config.site BUILD=$(cc -dumpmachine) HOST=wasm32-wasi
}
build_make () {
  if [ "${CC:-}" = wasixcc ]; then WASIXCC_RUN_WASM_OPT=yes make -j"$JOBS" "$@"; else make -j"$JOBS" "$@"; fi
}
# configure_make <name> <source folder> [configure arguments]: in an empty $OUT/<name>-$KIND, installed into its install/.
configure_make () {
  local name=$1 src=$2; shift 2
  local dir=$OUT/$name-$KIND
  rm -rf "$dir"; mkdir -p "$dir"
  (cd "$dir"
   [ "$KIND" = linux ] || set -- --host="$HOST" --build="$BUILD" "$@"
   "$src/configure" --prefix="$dir/install" "$@" > configure.log 2>&1 || { echo "$KIND $name: configure failed ($dir/configure.log)"; exit 1; }
   build_make ${MAKE_ARGS[@]+"${MAKE_ARGS[@]}"} > make.log 2>&1 || { echo "$KIND $name: not built ($dir/make.log)"; grep -m8 -E 'error:|undefined symbol|\*\*\*' make.log | cut -c1-200; exit 1; })
}
# collect <name>: the programs of a build for our library, in $OUT/bin-wasm as a site ships them in /bin.
collect () {
  local f
  mkdir -p "$OUT/bin-wasm"
  for f in "$OUT/$1-wasm"/* "$OUT/$1-wasm"/*/* "$OUT/$1-wasm"/src/*/*; do
    [ -f "$f" ] && [ -x "$f" ] && [ "$(head -c 4 "$f" | od -An -tx1 | tr -d ' ')" = 0061736d ] || continue
    cp "$f" "$OUT/bin-wasm/"
  done
}
# each <function>: calls it with KIND=linux and KIND=wasm, the second in the environment of our library.
each () {
  local fn=$1; shift
  [ $# -gt 0 ] || set -- linux wasm
  local kind
  for kind; do
    set +e
    ( set -e; KIND=$kind; [ $kind = linux ] || wasm_env; $fn )
    local st=$?
    set -e
    [ $st = 0 ] || { echo "$(basename "$0" .sh) $kind: FAILED"; return 1; }
    echo "$(basename "$0" .sh) $kind: built"
    [ $kind = linux ] || collect "$(basename "$0" .sh)"
  done
}
