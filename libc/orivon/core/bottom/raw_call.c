// What musl's Linux sources call (libc-top-half/musl/src/internal/syscall.h): the host's answer as it is, which is 0 or more, or
// minus an errno.
__attribute__((import_module("orivon_32v1"), import_name("syscall")))
long long __imported_orivon_32v1_syscall_raw(int number, long long a, long long b, long long c, long long d, long long e, long long f);

long __orivon_raw(long number, long long a, long long b, long long c, long long d, long long e, long long f) {
  return (long)__imported_orivon_32v1_syscall_raw((int)number, a, b, c, d, e, f);
}
