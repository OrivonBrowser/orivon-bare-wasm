#!/bin/bash
# What CMake does not build (a Rust library, say) is built here, incrementally, below BW_BUILD, where the add-on's CMakeLists.txt looks for it, and its
# notices are written to dist/libraries-notices.txt. The toolchain of scripts/env.sh is on PATH.
set -eu
MORE=$(cd "$(dirname "$0")" && pwd); out=$BW_BUILD/pack-words; mkdir -p "$out" "$MORE/dist"
if [ "$MORE/words/words.c" -nt "$out/libwords.a" ]; then
  wasixcc -O2 -c "$MORE/words/words.c" -o "$out/words.o"
  rm -f "$out/libwords.a"; llvm-ar rcs "$out/libwords.a" "$out/words.o"
fi
echo "words/words.c of this pack, under the licence of this repository (MIT)." > "$MORE/dist/libraries-notices.txt"
