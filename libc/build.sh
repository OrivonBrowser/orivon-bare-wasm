#!/bin/bash
# build.sh: builds wasix-libc with libc/patches/ applied and lays it into copies of the toolchain's sysroots, under build/sysroots.
# `BW_SYSROOTS=$PWD/build/sysroots . scripts/env.sh` then compiles against it. Two kinds are built:
#   exnref-ehpic  what env.sh's settings take (position-independent, exceptions)
#   forkpic       position-independent, with fork (C); it also lays sysroot-forkpiceh beside it, for C++
#   asyncify      with fork (sysroot); it also lays sysroot-forkeh beside it, where a C++ program with fork finds its exceptions
#   ehpic         the same with the older exception encoding (WASIXCC_WASM_EXCEPTIONS=legacy)
# libc.a, libwasi-emulated-mman.a (empty: all of it is in libc.a), libwasi-emulated-process-clocks.a, the startup files and the headers are built here; libc++ and compiler-rt are the toolchain's.
#   SRC    a wasix-libc tree to build as it is; without it the pinned source is fetched afresh and patched
#   OUT    where the sysroots go (build/sysroots)
#   BASE   sysroots to copy from ($BW_TOOLS/sysroots)
#   KINDS  which to build ("exnref-ehpic ehpic"); exnref-eh, eh and asyncify are the builds that are not position-independent
#   JOBS   make jobs, 2 by default
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
BW_TOOLS=${BW_TOOLS:-$ROOT/tools}
OUT=${OUT:-$ROOT/build/sysroots} BASE=${BASE:-$BW_TOOLS/sysroots} LLVM_BIN=${LLVM_BIN:-$BW_TOOLS/llvm/bin}
export PATH="$LLVM_BIN:$PATH" TARGET_ARCH=wasm32 TARGET_OS=wasix
if [ -z "${SRC:-}" ]; then
  bash "$ROOT/libc/source.sh" --fresh
  SRC=$ROOT/src/wasix-libc
fi
for kind in ${KINDS:-exnref-ehpic ehpic}; do
  case $kind in
    asyncify) root=sysroot; mk="-f Makefile PIC=no" ;;
    eh) root=sysroot-eh; mk="-f Makefile-eh PIC=no EXNREF_EH=no" ;;
    exnref-eh) root=sysroot-exnref-eh; mk="-f Makefile-eh PIC=no EXNREF_EH=yes" ;;
    ehpic) root=sysroot-ehpic; mk="-f Makefile-eh PIC=yes EXNREF_EH=no" ;;
    exnref-ehpic) root=sysroot-exnref-ehpic; mk="-f Makefile-eh PIC=yes EXNREF_EH=yes" ;;
    forkpic) root=sysroot-forkpic; mk="-f Makefile PIC=yes" ;;
    *) echo "unknown kind $kind" >&2; exit 64 ;;
  esac
  rm -rf "$SRC/sysroot" "$SRC/build/wasm32-wasi"
  log=$SRC/../libc-make-$kind.log
  # shellcheck disable=SC2086
  make -C "$SRC" -j "${JOBS:-2}" $mk CC=clang CHECK_SYMBOLS=no \
    EXTRA_CFLAGS="-O2 -DNDEBUG -ftls-model=local-exec -D_WASI_EMULATED_MMAN -D_WASI_EMULATED_PROCESS_CLOCKS -Wno-deprecated" > "$log" 2>&1 ||
    { grep -m20 -E 'error:|\*\*\*' "$log"; tail -5 "$log"; exit 1; }
  # clock() is counted in CLOCKS_PER_SEC: the toolchain's archive of it counts otherwise.
  # shellcheck disable=SC2086
  make -C "$SRC" $mk CC=clang CHECK_SYMBOLS=no EXTRA_CFLAGS="-O2 -DNDEBUG -ftls-model=local-exec -D_WASI_EMULATED_MMAN -D_WASI_EMULATED_PROCESS_CLOCKS -Wno-deprecated" \
    -o include_dirs "$SRC/sysroot/lib/wasm32-wasi/libwasi-emulated-process-clocks.a" >> "$log" 2>&1 || { tail -5 "$log"; exit 1; }
  mkdir -p "$OUT"
  rm -rf "${OUT:?}/$root"
  if [ $kind = forkpic ]; then
    # The toolchain ships no sysroot of this kind: the position-independent one, without the parts that are C++ and exceptions.
    cp -a "$BASE/sysroot-exnref-ehpic/." "$OUT/$root"
    rm -rf "$OUT/$root/include/c++"; rm -f "$OUT/$root/lib/wasm32-wasi/"libc++* "$OUT/$root/lib/wasm32-wasi/libunwind.a"
  else cp -a "$BASE/$root/." "$OUT/$root"; fi
  cp -a "$SRC/sysroot/include/." "$OUT/$root/include/"
  cp "$SRC/sysroot/lib/wasm32-wasi/libc.a" "$SRC/sysroot/lib/wasm32-wasi/libwasi-emulated-mman.a" "$SRC/sysroot/lib/wasm32-wasi/libwasi-emulated-process-clocks.a" "$SRC/sysroot/lib/wasm32-wasi/"*.o "$OUT/$root/lib/wasm32-wasi/"
  LLVM_RANLIB=$LLVM_BIN/llvm-ranlib node "$ROOT/libc/private-names.mjs" "$OUT/$root/lib/wasm32-wasi/libc.a" || exit 1
  bash "$ROOT/libc/tests/archive.sh" "$OUT/$root" || exit 1
  bash "$ROOT/libc/orivon/predefines/cxx.sh" "$OUT/$root" || exit 1
  case $kind in asyncify) how=fork ;; forkpic) how=forkpic ;; *ehpic) how=pic ;; *) how=eh ;; esac
  bash "$ROOT/libc/orivon/ffi/library.sh" "$OUT/$root" "$how" || exit 1
  bash "$ROOT/libc/orivon/names/libatomic.sh" "$OUT/$root" || exit 1
  bash "$ROOT/libc/orivon/programs/term/library.sh" "$OUT/$root" "$how" || exit 1
  bash "$ROOT/libc/tests/marks.sh" "$OUT/$root" "$how" || exit 1
  bash "$ROOT/libc/cxx.sh" "$OUT/$root" "$how" || exit 1
  rm -rf "$SRC/sysroot" "$SRC/build/wasm32-wasi"
  if [ $kind = asyncify ]; then
    rm -rf "${OUT:?}/sysroot-forkeh"; cp -a "$OUT/$root" "$OUT/sysroot-forkeh"
    bash "$ROOT/libc/cxx.sh" "$OUT/sysroot-forkeh" forkeh || exit 1
  elif [ $kind = forkpic ]; then
    rm -rf "${OUT:?}/sysroot-forkpiceh"; cp -a "$OUT/$root" "$OUT/sysroot-forkpiceh"
    bash "$ROOT/libc/cxx.sh" "$OUT/sysroot-forkpiceh" forkpiceh || exit 1
  fi
  echo "$kind: $OUT/$root"
done
