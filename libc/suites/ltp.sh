#!/bin/bash
# ltp.sh <ltp source> <out>: builds the Linux Test Project's own library twice, for this computer (<out>/native) and for
# WASIX (<out>/wasm), as `libc/test.sh --suite ltp` needs it before its first program. Needs autoconf and automake.
set -eu
src=$1 out=$2
ROOT_LIST=$(cd "$(dirname "$0")" && pwd)/ltp.list
[ -f "$out/native/lib/libltp.a" ] && [ -f "$out/wasm/lib/libltp.a" ] && exit 0
rm -rf "$out/native" "$out/wasm"; mkdir -p "$out"
cp -a "$src" "$out/native"
make -C "$out/native" autotools > "$out/autotools.log" 2>&1
cp -a "$out/native" "$out/wasm"
(cd "$out/native" && ./configure > configure.log 2>&1 && make -j "${JOBS:-4}" -C lib > lib.log 2>&1) || { echo "ltp: the library does not build here ($out/native)"; exit 1; }
# The harness includes Linux's own headers, which the library has not: it gets this computer's, after the library's.
mkdir -p "$out/uapi/asm"
cp -rL /usr/include/linux /usr/include/asm-generic "$out/uapi/"
for header in "$out"/uapi/asm-generic/*.h; do echo "#include <asm-generic/${header##*/}>" > "$out/uapi/asm/${header##*/}"; done
echo "#include <linux/byteorder/little_endian.h>" > "$out/uapi/asm/byteorder.h"
# Numbers the library already has stay its own, whatever Linux's headers say.
for name in errno:errno errno-base:errno socket:sys/socket fcntl:fcntl poll:poll mman:sys/mman mman-common:sys/mman resource:sys/resource; do
  echo "#include <${name#*:}.h>" > "$out/uapi/asm-generic/${name%%:*}.h"
done
# A 64-bit time is what every call here takes, as under the second numbers of a 32-bit kernel: without them LTP hands the
# first numbers its 32-bit timespec.
long="-D__NR_clock_gettime64=403 -D__NR_clock_settime64=404 -D__NR_clock_getres_time64=406 -D__NR_clock_nanosleep_time64=407 -D__NR_timer_gettime64=408 -D__NR_timer_settime64=409 -D__NR_timerfd_gettime64=410 -D__NR_timerfd_settime64=411 -D__NR_utimensat_time64=412 -D__NR_pselect6_time64=413 -D__NR_ppoll_time64=414 -D__NR_recvmmsg_time64=417 -D__NR_mq_timedsend_time64=418 -D__NR_mq_timedreceive_time64=419 -D__NR_semtimedop_time64=420 -D__NR_rt_sigtimedwait_time64=421 -D__NR_futex_time64=422 -D__NR_sched_rr_get_interval_time64=423"
(cd "$out/wasm" && export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no &&
  CPPFLAGS="-idirafter $out/uapi $long" ./configure --host=wasm32-wasi CC=wasixcc AR=llvm-ar RANLIB=llvm-ranlib > configure.log 2>&1 &&
  make -k -j "${JOBS:-4}" -C lib > ../wasm-lib.log 2>&1) || true
# One file needs a hint: the library's <linux/types.h> does not bring Linux's posix_types.
(cd "$out/wasm/lib" && export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no &&
  { make CC="wasixcc -include linux/posix_types.h" tst_fd.o; make tlibio.o; } >> ../../wasm-lib.log 2>&1) || true
# What does not compile for WASIX is left out of its library; a program that needs it does not link.
[ -f "$out/wasm/lib/libltp.a" ] || (cd "$out/wasm/lib" && llvm-ar rcs libltp.a ./*.o)
echo "ltp: built, $(llvm-ar t "$out/wasm/lib/libltp.a" | wc -l) files for WASIX, $(ar t "$out/native/lib/libltp.a" | wc -l) here"
