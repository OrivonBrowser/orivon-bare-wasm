# Sourced by the scripts beside it: the sources and defines of each add-on for WASIX.
S=${S:-$ROOT/src}
SODIUM_DEFS="-DSODIUM_STATIC=1 -D_GNU_SOURCE=1 -DCONFIGURED=1 -DDEV_MODE=1 -DHAVE_ATOMIC_OPS=1 -DHAVE_C11_MEMORY_FENCES=1 -DHAVE_GCC_MEMORY_FENCES=1
 -DHAVE_INLINE_ASM=1 -DHAVE_INTTYPES_H=1 -DHAVE_STDINT_H=1 -DHAVE_TI_MODE=1 -DNATIVE_LITTLE_ENDIAN=1 -DASM_HIDE_SYMBOL=.hidden -DTLS=_Thread_local
 -DHAVE_CATCHABLE_ABRT=1 -DHAVE_CLOCK_GETTIME=1 -DHAVE_GETPID=1 -DHAVE_NANOSLEEP=1 -DHAVE_POSIX_MEMALIGN=1 -DHAVE_PTHREAD=1 -DHAVE_PTHREAD_PRIO_INHERIT=1
 -DHAVE_RAISE=1 -DHAVE_SYSCONF=1 -DHAVE_SYS_PARAM_H=1 -DHAVE_SYS_RANDOM_H=1 -DHAVE_GETENTROPY=1 -DHAVE_WEAK_SYMBOLS=1"
SODIUM_CFLAGS="-fno-strict-aliasing -fwrapv -flax-vector-conversions"
sodium_sources () { find "$S/libsodium/src/libsodium" -name '*.c' | sort; }
UDX_SOURCES="cirbuf endian queue udx udx_rate udx_sack_tree udx_stream_table win_filter win_filter_f64 udx_bbr io_posix"
