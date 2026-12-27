// Whether the host answers a function of `orivon_32v1` other than `syscall`. A host older than the function ends a program that
// calls it, and does not know the number either, so the answer is asked for before the first call. errno is left as it is.
long __orivon_raw(long number, long long a, long long b, long long c, long long d, long long e, long long f);

int __orivon_host_has(int bit) {
  // 0 unasked; else the answer plus 1, and 1 where there is none.
  static long known;
  long functions = __atomic_load_n(&known, __ATOMIC_RELAXED);
  if (!functions) {
    // 1000000: a bit for each thing the host has beside Linux's numbers (INTERFACES.md C1). Asked for here: 2 `preempt`, 4 the
    // three `dl_` functions, 32 the calls that follow mapped files.
    long answer = __orivon_raw(1000000, 0, 0, 0, 0, 0, 0);
    functions = answer > 0 ? answer + 1 : 1;
    __atomic_store_n(&known, functions, __ATOMIC_RELAXED);
  }
  return ((functions - 1) & bit) != 0;
}
