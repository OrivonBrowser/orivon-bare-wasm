# Code written for one processor

| name | verdict | what a developer reads |
|---|---|---|
| x86 vector code (`xmmintrin.h` to `immintrin.h`, AVX, AVX2, FMA) | different | Add `--config=<sysroot>/include/compat/x86.cfg` (or `x86-avx2.cfg`): it becomes WebAssembly vectors. The string-compare instructions of SSE4.2 are missing. |
| `wmmintrin.h` (AES, carry-less multiply) | different | Works with `x86.cfg`, computed in software: many times slower and not in constant time. |
| ARM vector code (`arm_neon.h`) | different | Add `--config=<sysroot>/include/compat/neon.cfg`: it becomes WebAssembly vectors. |
| Inline assembly | limit | Does not compile. A build with the program's assembly switched off works. |
| `cpuid.h`, `__builtin_cpu_supports` | different | Every feature is answered no, so a program takes its plain path. |
| `__rdtsc`, `__builtin_ia32_pause` | different | The counter counts nanoseconds of the monotonic clock; pause does nothing. |
| `sys/io.h`, `iopl`, `ioperm` | full | Ports are refused as to an ordinary user. |
| `__builtin_return_address` | different | Does not exist. With `-include <sysroot>/include/compat/return-address.h` it answers 0, as where no caller can be found. |
| `asm/unistd.h`, `sys/reg.h`, `cpu_set_t` macros | full | As on Linux. |
| A 64-bit build (`wasm64`) | limit | There is none: the C library and the host are 32-bit. |
| Code that assumes 8-byte pointers | limit | Pointers and `long` are 4 bytes. `porting-32-bit.md` lists where that breaks and the flags that find it. |
| Floating point environment | limit | Every `FE_*` name exists. Rounding is to nearest only and `fesetround` of another mode fails; no flag is ever set, so `fetestexcept` answers 0 and `feraiseexcept` and `feenableexcept` of one fail. |

## Measured

- Each program's output equals what Linux prints: zstd (x86 SSE, AVX2 and NEON flags), libwebp (x86, NEON), stb_image (NEON),
  RapidJSON (x86, NEON), xxHash (SSE, AVX2, NEON): `bash libc/test.sh --suite portable-<name>`.
- SIMDe's x86 tests pass on SIMDe's functions (11 of 11 files) and, for SSE to SSE4.2, on these headers (6 of 6 files, 521 of 521
  functions); 34 of its NEON test files pass: `bash libc/test.sh --suite portable-simde`.
