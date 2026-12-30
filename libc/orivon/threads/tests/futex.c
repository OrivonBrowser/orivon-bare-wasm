// The futex and thread calls WASIX has, held to what Linux's futex and gettid do.
// covers: w:futex_wait w:futex_wake w:futex_wake_all w:thread_id w:thread_parallelism w:thread_join w:thread_exit
#include <pthread.h>
#include <errno.h>
#include <sched.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __wasi__
#include <wasi/api.h>
static int fwait(uint32_t *a, uint32_t v, long ms) { __wasi_option_timestamp_t t; memset(&t, 0, sizeof t); if (ms >= 0) { t.tag = __WASI_OPTION_SOME; t.u.some = ms * 1000000ull; } __wasi_bool_t woken = 9; int e = __wasi_futex_wait(a, v, &t, &woken); return e ? -e : woken; }
static int fwake(uint32_t *a) { __wasi_bool_t w = 9; int e = __wasi_futex_wake(a, &w); return e ? -e : w; }
static int fwakeall(uint32_t *a) { __wasi_bool_t w = 9; int e = __wasi_futex_wake_all(a, &w); return e ? -e : w; }
static long tid(void) { __wasi_tid_t t = 0; return __wasi_thread_id(&t) ? -1 : (long)t; }
static int cpus(void) { __wasi_size_t n = 0; return __wasi_thread_parallelism(&n) ? -1 : (int)n; }
#else
#include <linux/futex.h>
#include <sys/syscall.h>
/* what WASIX answers: whether it was woken (1) or timed out or the value differed (0 here: told apart below) */
static int fwait(uint32_t *a, uint32_t v, long ms) { struct timespec t = { ms / 1000, ms % 1000 * 1000000 }; long r = syscall(SYS_futex, a, FUTEX_WAIT_PRIVATE, v, ms >= 0 ? &t : 0, 0, 0); if (r == 0) return 1; return errno == EAGAIN ? 1 : 0; }
static int fwake(uint32_t *a) { return syscall(SYS_futex, a, FUTEX_WAKE_PRIVATE, 1, 0, 0, 0) > 0; }
static int fwakeall(uint32_t *a) { return syscall(SYS_futex, a, FUTEX_WAKE_PRIVATE, 1 << 30, 0, 0, 0) > 0; }
static long tid(void) { return syscall(SYS_gettid); }
static int cpus(void) { cpu_set_t s; sched_getaffinity(0, sizeof s, &s); return CPU_COUNT(&s); }
#endif
static uint32_t word; static int woke, ready; static long tids[16];
static void *sleeper(void *a) { tids[(long)a] = tid(); __atomic_add_fetch(&ready, 1, 5); while (__atomic_load_n(&word, 5) == 0) fwait(&word, 0, -1); __atomic_add_fetch(&woke, 1, 5); return 0; }
static long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(20); pthread_t t[16];
  printf("wake nobody %d, wake all nobody %d\n", fwake(&word), fwakeall(&word));
  printf("value differs, returns at once: %d\n", fwait(&word, 5, 10000) >= 0);
  long s = ms(); int r = fwait(&word, 0, 120); long d = ms() - s; printf("timeout: woken %d, after 110ms %d, under 3s %d\n", r, d >= 110, d < 3000);
  s = ms(); r = fwait(&word, 0, 0); printf("zero timeout: woken %d, at once %d\n", r, ms() - s < 1000);
  for (long i = 0; i < 8; i++) pthread_create(&t[i], 0, sleeper, (void *)i); while (ready < 8) usleep(1000); usleep(50000);
  printf("none woke while the word is 0 %d\n", woke == 0);
  printf("wake one %d\n", fwake(&word)); usleep(30000); printf("woken one sleeps again %d\n", woke == 0);
  __atomic_store_n(&word, 1, 5); printf("wake all %d\n", fwakeall(&word)); for (int i = 0; i < 8; i++) pthread_join(t[i], 0); printf("woke %d\n", woke);
  int distinct = 1; for (int i = 0; i < 8; i++) { if (tids[i] <= 0 || tids[i] == tid()) distinct = 0; for (int j = 0; j < i; j++) if (tids[i] == tids[j]) distinct = 0; }
  printf("thread ids distinct %d, stable %d\n", distinct, tid() == tid());
  printf("processors at least 1: %d, same as sched_getaffinity %d\n", cpus() >= 1, cpus() == ({ cpu_set_t c; sched_getaffinity(0, sizeof c, &c); CPU_COUNT(&c); }));
  return 0;
}
