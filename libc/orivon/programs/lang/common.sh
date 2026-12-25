# Sourced by the recipes of this folder. A recipe fetches a program's pinned source and builds it twice, with no patch of its
# own: with this computer's compiler under $OUT/<name>-linux, and with our C library (the build with fork) under
# $OUT/<name>-wasm. Needs scripts/env.sh sourced and libc/dev.sh eh fork run. PROG_OUT and JOBS may be set.
#   recipe.sh [linux|wasm] [test]     builds, or runs the program's own tests
# Nothing a source brings is run on this computer outside the sandbox of libc/test.sh: configure and make run in it too.
set -eu
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)
HERE=$ROOT/libc/orivon/programs/lang
OUT=${PROG_OUT:-$ROOT/build/programs-lang}
JOBS=${JOBS:-2}
mkdir -p "$OUT/src" "$OUT/dl"

fetch () { # fetch <url> <sha256>: unpacked under $OUT/src, once
  local file=$OUT/dl/${1##*/}
  [ -f "$file" ] || { curl -sSfL --connect-timeout 20 --max-time 900 -o "$file.part" "$1" && mv "$file.part" "$file"; }
  echo "$2  $file" | sha256sum -c - > /dev/null
  [ -f "$file.unpacked" ] || { tar xf "$file" -C "$OUT/src" && touch "$file.unpacked"; }
}

# sandbox <folder> <command>...: the sandbox of test.sh, started in the folder.
sandbox () { local folder=$1; shift; mkdir -p "$folder"; bash "$ROOT/libc/test.sh" --run "$folder" "$@"; }

# Writes $OUT/wasm-env.sh, sourced inside the sandbox by a build with our library. configure runs without wasm-opt (its link
# tests call functions by the wrong type, which wasm-opt cannot read) and make with it, for fork().
wasm_env_file () {
  local llvm; llvm=$(dirname "$(dirname "$(readlink -f "$(command -v llvm-ar)")")")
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
