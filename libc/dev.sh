#!/bin/bash
# dev.sh [kind...]: builds the C library again after a change, only what the change reaches, and lays the sysroots build.sh makes
# under build/sysroots. The first run of a kind builds it all (some minutes), later ones take seconds.
#   eh   exceptions, no fork (sysroot-exnref-eh); fork  asyncify, with fork and vfork (sysroot); pic  shared libraries (sysroot-exnref-ehpic)
#   forkpic  shared libraries and fork together, for C without exceptions (sysroot-forkpic)
#   forkeh  C++ with exceptions and fork (sysroot-forkeh); forkpiceh the same with shared libraries (sysroot-forkpiceh)
# With no kind: eh and fork. JOBS: make jobs, all processors by default. An error prints the compiler's own lines.
# Run it again after adding a file to libc/orivon/. After changing a file of src/wasix-libc itself, libc/patch.sh keeps the change.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd); SRC=$ROOT/src/wasix-libc OUT=${OUT:-$ROOT/build/sysroots}
BW_TOOLS=${BW_TOOLS:-$ROOT/tools}; BASE=${BASE:-$BW_TOOLS/sysroots}
export PATH="$BW_TOOLS/llvm/bin:$PATH" TARGET_ARCH=wasm32 TARGET_OS=wasix
bash "$ROOT/libc/source.sh" > /dev/null
mkdir -p "$OUT" "$ROOT/build"
for kind in ${*:-eh fork}; do
  case $kind in
    fork) root=sysroot; mk="-f Makefile PIC=no" ;;
    eh) root=sysroot-exnref-eh; mk="-f Makefile-eh PIC=no EXNREF_EH=yes" ;;
    pic) root=sysroot-exnref-ehpic; mk="-f Makefile-eh PIC=yes EXNREF_EH=yes" ;;
    forkpic) root=sysroot-forkpic; mk="-f Makefile PIC=yes" ;;
    # The fork build again with a C++ library that throws: made from the fork sysroot, which is built first.
    forkeh) root=sysroot-forkeh;
      bash "$ROOT/libc/dev.sh" fork || exit 1
      rm -rf "$OUT/$root"; cp -a "$OUT/sysroot" "$OUT/$root"
      bash "$ROOT/libc/cxx.sh" "$OUT/$root" forkeh || exit 1
      echo "forkeh: built"; continue ;;
    # The same for the build with shared libraries and fork, made from its C sysroot.
    forkpiceh) root=sysroot-forkpiceh;
      bash "$ROOT/libc/dev.sh" forkpic || exit 1
      rm -rf "$OUT/$root"; cp -a "$OUT/sysroot-forkpic" "$OUT/$root"
      bash "$ROOT/libc/cxx.sh" "$OUT/$root" forkpiceh || exit 1
      echo "forkpiceh: built"; continue ;;
    *) echo "unknown kind $kind" >&2; exit 64 ;;
  esac
  log=$ROOT/build/dev-$kind.log; new=$ROOT/build/dev/$kind
  # shellcheck disable=SC2086
  run () { make -C "$SRC" -j "${JOBS:-$(nproc)}" $mk SYSROOT="$1" OBJDIR="build/dev-$kind" CC=clang CHECK_SYMBOLS=no \
    EXTRA_CFLAGS="-O2 -DNDEBUG -ftls-model=local-exec -D_WASI_EMULATED_MMAN -D_WASI_EMULATED_PROCESS_CLOCKS -Wno-deprecated" "${@:2}"; }
  bad () { grep -m30 -E 'error:|\*\*\*' "$log" || tail -8 "$log"; echo "$kind: NOT BUILT ($log)"; exit 1; }
  # The headers are laid apart and only those that differ are taken, so that a source is compiled again only when its header changed.
  rm -rf "$new.headers"; run "$new.headers" include_dirs > "$log" 2>&1 || bad
  mkdir -p "$new/include"; rsync -rc --delete "$new.headers/include/" "$new/include/"
  rm -f "$new/lib/wasm32-wasi/libc.a"
  run "$new" -o include_dirs "$new/lib/wasm32-wasi/libc.a" >> "$log" 2>&1 || bad
  run "$new" -o include_dirs startup_files >> "$log" 2>&1 || bad
  rm -f "$new/lib/wasm32-wasi/libwasi-emulated-mman.a"
  run "$new" -o include_dirs "$new/lib/wasm32-wasi/libwasi-emulated-mman.a" >> "$log" 2>&1 || bad
  # The other archive a change of a header reaches: clock() is counted in CLOCKS_PER_SEC.
  rm -f "$new/lib/wasm32-wasi/libwasi-emulated-process-clocks.a"
  run "$new" -o include_dirs "$new/lib/wasm32-wasi/libwasi-emulated-process-clocks.a" >> "$log" 2>&1 || bad
  if [ ! -d "$OUT/$root" ]; then
    # The toolchain ships no sysroot of this kind: the position-independent one, without the parts that are C++ and exceptions.
    if [ $kind = forkpic ]; then
      cp -a "$BASE/sysroot-exnref-ehpic/." "$OUT/$root"
      rm -rf "$OUT/$root/include/c++"; rm -f "$OUT/$root/lib/wasm32-wasi/"libc++* "$OUT/$root/lib/wasm32-wasi/libunwind.a"
    else cp -a "$BASE/$root/." "$OUT/$root"; fi
  fi
  rsync -rc "$new/include/" "$OUT/$root/include/"
  cp "$new/lib/wasm32-wasi/libc.a" "$new/lib/wasm32-wasi/libwasi-emulated-mman.a" "$new/lib/wasm32-wasi/libwasi-emulated-process-clocks.a" "$new/lib/wasm32-wasi/"*.o "$OUT/$root/lib/wasm32-wasi/"
  node "$ROOT/libc/private-names.mjs" "$OUT/$root/lib/wasm32-wasi/libc.a" > /dev/null || exit 1
  bash "$ROOT/libc/tests/archive.sh" "$OUT/$root" || exit 1
  bash "$ROOT/libc/orivon/predefines/cxx.sh" "$OUT/$root" || exit 1
  bash "$ROOT/libc/orivon/ffi/library.sh" "$OUT/$root" "$kind" || exit 1
  bash "$ROOT/libc/orivon/names/libatomic.sh" "$OUT/$root" || exit 1
  bash "$ROOT/libc/orivon/programs/term/library.sh" "$OUT/$root" "$kind" || exit 1
  bash "$ROOT/libc/tests/marks.sh" "$OUT/$root" "$kind" || exit 1
  bash "$ROOT/libc/cxx.sh" "$OUT/$root" "$kind" || exit 1
  echo "$kind: built, $(grep -c ' -c ' "$log") files compiled"
done
