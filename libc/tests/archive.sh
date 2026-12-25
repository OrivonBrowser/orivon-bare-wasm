#!/bin/bash
# archive.sh <sysroot>: what a program built for Linux finds in the C library with no other library named: the memory calls are in libc.a, and
# libwasi-emulated-mman.a defines nothing, since a second copy of them would be a duplicate symbol. Both build scripts run it.
set -u
lib=$1/lib/wasm32-wasi; bad=0; NM=${LLVM_BIN:-${BW_TOOLS:+$BW_TOOLS/llvm/bin}}; NM=${NM:+$NM/}llvm-nm
defined=$("$NM" --defined-only -P "$lib/libc.a" 2> /dev/null | awk '$2 ~ /[TWDVBR]/ {print $1}' | sort -u)
for name in mmap munmap msync mprotect mremap mincore madvise posix_madvise mlock munlock mlockall munlockall shm_open pthread_create dlopen; do
  [ "$name" = dlopen ] && [[ $1 != *pic ]] && continue
  grep -qx "$name" <<< "$defined" || { echo "archive: libc.a has no $name"; bad=1; }
done
left=$("$NM" --defined-only -P "$lib/libwasi-emulated-mman.a" 2> /dev/null | grep -c ' [TWDVBR] ')
[ "$left" = 0 ] || { echo "archive: libwasi-emulated-mman.a still defines $left names"; bad=1; }
exit $bad
