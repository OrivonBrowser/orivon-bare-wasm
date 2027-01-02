#!/bin/bash
# build.sh [<add-on>]...: the add-ons for a page's own thread (page/deps.json), each one small program, as build/page/<name>.node.wasm.
# Needs the sources (`node page/fetch.mjs`) and the toolchain of page/toolchain.sh: a page runs plain WASI, not WASIX. WASI_SDK_PATH and WASM_OPT name another
# copy of the same two versions.
set -euo pipefail
cd "$(dirname "$0")/.."
WASI_SDK_PATH=${WASI_SDK_PATH:-$PWD/tools/page/wasi-sdk} WASM_OPT=${WASM_OPT:-$PWD/tools/page/binaryen/bin/wasm-opt}
[ "$(head -1 "$WASI_SDK_PATH/VERSION" 2> /dev/null)" = 34.0 ] || { echo "no wasi-sdk 34.0 at $WASI_SDK_PATH: page/toolchain.sh fetches it" >&2; exit 1; }
[[ "$("$WASM_OPT" --version 2> /dev/null)" = *"version 133 "* ]] || { echo "no wasm-opt of binaryen 133 at $WASM_OPT: page/toolchain.sh fetches it" >&2; exit 1; }
OUT=build/page
mkdir -p "$OUT"
[ -d page/node_modules/emnapi ] || (cd page && npm ci --no-audit --no-fund --ignore-scripts)
NPM=page/node_modules

S=page/src

CFLAGS=(--target=wasm32-wasip1 -O3 -DNDEBUG -msimd128 -mbulk-memory -msign-ext -mnontrapping-fptoint -mmultivalue
  -ffunction-sections -fdata-sections -fvisibility=hidden -DNAPI_VERSION=9 -DNODE_GYP_MODULE_NAME=page
  -Ipage/uv -I$NPM/emnapi/include/node -I$NPM/bare-compat-napi/include)
# The encoding of exceptions the SDK's own C++ library has: a browser refuses a program that holds both.
CXXFLAGS=(-std=c++20 -fwasm-exceptions -mllvm -wasm-use-legacy-eh=false -fno-rtti)
LDFLAGS=(--target=wasm32-wasip1 -fwasm-exceptions -O3 -mexec-model=reactor -Wl,--gc-sections -Wl,--import-undefined -Wl,--strip-all
  -Wl,--export=napi_register_wasm_v1 -Wl,--export=node_api_module_get_api_version_v1 -Wl,--export=malloc -Wl,--export=free -Wl,--export-table -Wl,--growable-table -Wl,-z,stack-size=262144 -Wl,--stack-first
  -L$NPM/emnapi/lib/wasm32-wasip1 -lemnapi-basic -lunwind)

CC=$WASI_SDK_PATH/bin/clang CXX=$WASI_SDK_PATH/bin/clang++

objects=() running=0
ended() { wait -n || { echo "a source did not compile" >&2; exit 1; }; }

compile() { # <compiler> <source> [flags]
  local compiler=$1 source=$2 object
  shift 2
  object=$OUT/objects/$(echo "$source" | tr '/' '_').o
  mkdir -p "$OUT/objects"
  if [ "$compiler" = c ]; then "$CC" "${CFLAGS[@]}" "$@" -c "$source" -o "$object" & else "$CXX" "${CFLAGS[@]}" "${CXXFLAGS[@]}" "$@" -c "$source" -o "$object" & fi
  objects+=("$object")
  running=$((running + 1))
  while [ "$running" -ge "${JOBS:-4}" ]; do ended; running=$((running - 1)); done
}

link() { # <name>
  while [ "$running" -gt 0 ]; do ended; running=$((running - 1)); done
  "$CXX" "${objects[@]}" "${LDFLAGS[@]}" -o "$OUT/$1.node.wasm"
  "$WASM_OPT" -O3 --enable-simd --enable-bulk-memory --enable-sign-ext --enable-nontrapping-float-to-int --enable-mutable-globals \
    --enable-multivalue --enable-exception-handling --enable-reference-types --enable-bulk-memory-opt --enable-call-indirect-overlong "$OUT/$1.node.wasm" -o "$OUT/$1.node.wasm"
  # The linker takes a missing function for one the page gives, and the page gives Node-API alone.
  node --no-warnings --experimental-wasm-exnref -e "const lost = WebAssembly.Module.imports(new WebAssembly.Module(require('fs').readFileSync('$OUT/$1.node.wasm'))).filter((one) => one.module !== 'wasi_snapshot_preview1' && !/^(napi|node_api|_?emnapi)_/.test(one.name)); if (lost.length > 0) { console.error('$1 lacks', lost.map((one) => one.name).join(' ')); process.exit(1) }"
  echo "$1: $(stat -c %s "$OUT/$1.node.wasm") bytes"
  objects=()
}

udx_native() {
  local file
  for file in cirbuf endian queue udx udx_rate udx_sack_tree udx_stream_table win_filter win_filter_f64 udx_bbr; do
    compile c "$S/libudx/src/$file.c" -std=gnu99 -I$S/libudx/include
  done
  for file in uv udp udx-io; do compile c "page/uv/$file.c" -std=gnu11 -Wall -Wextra -I$S/libudx/include -I$S/libudx/src; done
  compile c page/uv/napi.c -std=gnu11 -Wall -Wextra
  compile c++ $S/udx-native/binding.cc -include page/uv/napi-names.h -I$S/libudx/include -I$S/libjstl-udx-quickbit/include
  link udx-native
}

# The ones that only compute: no socket, timer or thread, so nothing of libuv but its header, which rabin-native includes.
quickbit_native() {
  compile c $S/libsimdle/src/extern.c -std=gnu99 -I$S/libsimdle/include
  compile c $S/libquickbit/src/quickbit.c -std=gnu99 -I$S/libquickbit/include -I$S/libsimdle/include
  compile c page/uv/plain.c -std=gnu11 -Wall -Wextra
  compile c++ $S/quickbit-native/binding.cc -include page/uv/napi-names.h -I$S/libquickbit/include -I$S/libsimdle/include -I$S/libjstl-udx-quickbit/include
  link quickbit-native
}

simdle_native() {
  compile c $S/libsimdle/src/extern.c -std=gnu99 -I$S/libsimdle/include
  compile c page/uv/plain.c -std=gnu11 -Wall -Wextra
  compile c++ $S/simdle-native/binding.cc -include page/uv/napi-names.h -I$S/libsimdle/include -I$S/libjstl-sodium-simdle/include
  link simdle-native
}

rabin_native() {
  compile c $S/librabin/src/rabin.c -std=gnu99 -I$S/librabin/include
  compile c page/uv/plain.c -std=gnu11 -Wall -Wextra
  compile c $S/rabin-native/binding.c -std=gnu11 -include page/uv/napi-names.h -I$S/librabin/include
  link rabin-native
}

crc_native() {
  local file
  for file in arm endian generic lookup; do compile c "$S/libcrc/src/$file.c" -std=gnu99 -I$S/libcrc/include; done
  compile c page/uv/plain.c -std=gnu11 -Wall -Wextra
  compile c $S/crc-native/binding.c -std=gnu11 -include page/uv/napi-names.h -I$S/libcrc/include
  link crc-native
}

# libsodium is built without its own configure step, as the package builds it: these are what its CMakeLists.txt says of a system, for plain WASI.
# Nothing there locks or protects memory and there are no threads; the binding answers those calls (plugin/runtime/page/sodium-native.cjs). Without
# HAVE_TI_MODE, which the package sets everywhere: WebAssembly multiplies 64 bits at most, and the curves are twice as fast in 32-bit limbs.
sodium_native() {
  rm -rf "$OUT/libsodium" && mkdir -p "$OUT/libsodium" && cp -a $S/libsodium/src $S/libsodium/builds "$OUT/libsodium/"
  cp "$OUT/libsodium/builds/msvc/version.h" "$OUT/libsodium/src/libsodium/include/sodium/version.h"
  local include=$OUT/libsodium/src/libsodium/include file
  local defines=(-DSODIUM_STATIC=1 -D_GNU_SOURCE=1 -DCONFIGURED=1 -DDEV_MODE=1 -DHAVE_ATOMIC_OPS=1 -DHAVE_C11_MEMORY_FENCES=1 -DHAVE_GCC_MEMORY_FENCES=1
    -DHAVE_INLINE_ASM=1 -DHAVE_INTTYPES_H=1 -DHAVE_STDINT_H=1 -DHAVE_CLOCK_GETTIME=1 -DHAVE_GETENTROPY=1 -DHAVE_SYS_RANDOM_H=1
    -DHAVE_NANOSLEEP=1 -DHAVE_POSIX_MEMALIGN=1 -DHAVE_WEAK_SYMBOLS=1 -DNATIVE_LITTLE_ENDIAN=1)
  while read -r file; do
    compile c "$file" -std=gnu11 -fno-strict-aliasing -fwrapv -flax-vector-conversions "${defines[@]}" -I"$include/sodium" -I"$include"
  done < <(find "$OUT/libsodium/src/libsodium" -name '*.c' | sort)
  for file in tweak pbkdf2; do compile c "$S/sodium-native/extensions/$file/$file.c" -DSODIUM_STATIC=1 -I"$include" -I"$include/sodium"; done
  for file in uv udp; do compile c "page/uv/$file.c" -std=gnu11 -Wall -Wextra; done
  compile c page/uv/napi.c -std=gnu11 -Wall -Wextra
  compile c++ $S/sodium-native/binding.cc -include page/uv/napi-names.h -DSODIUM_STATIC=1 -I"$include" -I$S/libjstl-sodium-simdle/include
  link sodium-native
}

[ $# -gt 0 ] || set -- crc-native quickbit-native rabin-native simdle-native sodium-native udx-native
for name in "$@"; do "${name//-/_}"; done
