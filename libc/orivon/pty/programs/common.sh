# Sourced by the recipes here. Each fetches its pinned source and builds it twice, with this computer's compiler and with
# our C library (the build with fork), under $OUT/<name>-{linux,wasm}. Needs scripts/env.sh sourced and libc/dev.sh run.
set -eu
B=${MIRROR:-http://archive.ubuntu.com/ubuntu/pool/main}
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)
OUT=${OUT:-$ROOT/build/pty-programs}
mkdir -p "$OUT/src"
fetch () { # fetch <pool path> <sha256>: unpacked under $OUT/src
  local file=$OUT/src/$(basename "$1")
  [ -f "$file" ] || curl -sSfL --max-time 300 -o "$file" "$B/$1"
  echo "$2  $file" | sha256sum -c - > /dev/null
  tar xf "$file" -C "$OUT/src"
}
# The environment of a build with our library: autoconf sees a compiler whose programs it cannot run. configure runs without
# wasm-opt (its link tests call functions by the wrong type, which wasm-opt cannot read) and make with it, for fork().
wasm_env () {
  export WASIXCC_SYSROOT_PREFIX=$ROOT/build/sysroots WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=no
  export BUILDING_WASM=yes CC=wasixcc CXX=wasix++ AR=llvm-ar RANLIB=llvm-ranlib NM=llvm-nm CFLAGS="-O1 -w -D_GNU_SOURCE"
}
# make for either build; with our library the sources also get compat.h, which configure must not see in its output.
build_make () {
  if [ -z "${BUILDING_WASM:-}" ]; then make "$@"; return; fi
  WASIXCC_RUN_WASM_OPT=yes make "$@" CFLAGS="$CFLAGS ${COMPAT--include $ROOT/libc/orivon/pty/programs/compat.h}"
}
