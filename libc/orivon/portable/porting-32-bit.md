# Porting code that assumes a 64-bit Linux

Here a pointer, `long` and `size_t` are 4 bytes, as on 32-bit Linux. `off_t` and `time_t` are 8 bytes, unlike old 32-bit Linux, so
large files and dates after 2038 need nothing. `long long`, `__int128` and 64-bit atomics work.

Build once with these and read every warning:

```
-Wshorten-64-to-32 -Wformat -Wshift-count-overflow -Wconstant-conversion -Wcast-function-type-mismatch
```

| | Where 64 bits are assumed | What happens here | What finds it | What to write |
|---|---|---|---|---|
| 1 | `long` holds a 64-bit number: a counter, a file size, a hash | The top half is lost | `-Wshorten-64-to-32` | `int64_t`, `uint64_t` |
| 2 | `1L << 40`, `1UL << bit` in a 64-bit mask | Undefined, often 0 | `-Wshift-count-overflow` for a constant; nothing for a variable | `1ULL << bit` |
| 3 | `%lu` or `%ld` for a 64-bit value, `%lx` for a `uint64_t` | Wrong numbers, then wrong arguments after it | `-Wformat` | `PRIu64`, `%llu` |
| 4 | A pointer kept in a `uint64_t` or read back from one | Works, but a structure shared with other code changes size | nothing: clang is silent for a wider integer; search for `uint64_t` next to `*)` | `uintptr_t` |
| 5 | Tags or a second value in the top bits of a pointer (`p >> 48`, NaN boxing) | The bits are not there, or are part of the address | nothing: search for `>> 48`, `<< 48`, `0xffff000000000000` | a structure, or the program's own 32-bit build |
| 6 | A structure laid out by hand with 8-byte pointers: fixed offsets, `sizeof` written as a number | Fields read at the wrong place | `_Static_assert(sizeof(struct x) == N)` | `offsetof`, `sizeof` |
| 7 | `SIZE_MAX`, `ULONG_MAX` or `0xffffffffffffffff` meaning "64 bits of ones" | A shorter value, or a comparison never true | `-Wconstant-conversion` | `UINT64_MAX` |
| 8 | A huge reservation of address space (an allocator or a database mapping 64 GB or 1 TB) | `ENOMEM`: the whole program has at most 4 GB, and `malloc` gives at most 2 GB | nothing: it fails at run time | the program's 32-bit setting, or a smaller size |
| 9 | Sizes computed as `count * size` in `size_t` for more than 4 GB | Wraps to a small number | `-fsanitize=unsigned-integer-overflow` while testing | check before multiplying, `calloc` |
| 10 | `#ifdef __x86_64__` / `__aarch64__` with `#error` or a 32-bit x86 path otherwise | Does not build | the build | test `__SIZEOF_POINTER__`, or `__wasm__` |

Not about width, but met in the same port: a function called through a pointer of another type ends the program here
(`-Wcast-function-type-mismatch`).

## A 64-bit build

There is none. What one would need:

| Part | State |
|---|---|
| Compiler | clang targets `wasm64`. A program with no C library builds. |
| Engine | Runs a 64-bit memory: such a program, calling `wasix_64v1.fd_write`, prints under Node 24. |
| C library, compiler runtime, C++ library | Built for `wasm32` only. `wasix-libc` carries `build64.sh`, which generates the `wasix_64v1` bindings; the headers here are the 32-bit ones. |
| Host | Refuses a program with a 64-bit memory and answers `wasix_32v1` only. It would need every `wasix_64v1` call and `orivon` call again, with 8-byte pointers and structures, passed as `BigInt`. |
