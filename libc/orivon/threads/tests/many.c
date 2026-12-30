// Load: 300 threads alive together, 10 million items through a queue, atomics of 1 to 16 bytes from 8 threads, a computing thread beside others.
// native: -latomic
// limit: 90
// covers: f:pthread_create b:35
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static pthread_barrier_t B; static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t ne = PTHREAD_COND_INITIALIZER, nf = PTHREAD_COND_INITIALIZER;
static __thread long tls = 7; static long ids[300];
static void *stand(void *a) { long i = (long)a; if (tls != 7) return (void *)1; tls = i; char buf[2048]; memset(buf, i, sizeof buf); pthread_barrier_wait(&B); usleep(1000); return (void *)(long)(tls != i || buf[2047] != (char)i); }
static long q[1024], h, tl; static long long total; static int producers = 4;
#define N 10000000L
static void *prod(void *a) { long from = (long)a; for (long i = from; i < N; i += 4) { pthread_mutex_lock(&M); while (h - tl == 1024) pthread_cond_wait(&nf, &M); if (h == tl) pthread_cond_broadcast(&ne); q[h++ % 1024] = i; pthread_mutex_unlock(&M); } pthread_mutex_lock(&M); producers--; pthread_cond_broadcast(&ne); pthread_mutex_unlock(&M); return 0; }
static void *cons(void *a) { long long s = 0; long n = 0, batch[64]; for (;;) { pthread_mutex_lock(&M); while (h == tl && producers) pthread_cond_wait(&ne, &M); if (h == tl) { pthread_mutex_unlock(&M); break; } int k = 0; if (h - tl == 1024) pthread_cond_broadcast(&nf); while (k < 64 && h != tl) batch[k++] = q[tl++ % 1024]; pthread_cond_signal(&nf); pthread_mutex_unlock(&M); for (int i = 0; i < k; i++) s += batch[i]; n += k; } __atomic_add_fetch(&total, s, 5); return (void *)n; }
static _Atomic uint8_t a8; static _Atomic uint16_t a16; static _Atomic uint32_t a32; static _Atomic uint64_t a64; static uint64_t cas; static uint32_t fl; static unsigned __int128 a128; static atomic_flag flag = ATOMIC_FLAG_INIT; static long guarded;
static double dbl; static struct three { char c[3]; } a3; static struct big { long x, y, z; } abig;
static void *atom(void *a) { for (int i = 0; i < 20000; i++) { a8++; atomic_fetch_add(&a16, 1); a32 += 1; atomic_fetch_add(&a64, 1); uint64_t o = __atomic_load_n(&cas, 0); while (!__atomic_compare_exchange_n(&cas, &o, o + 3, 1, 5, 5)) ;
  unsigned __int128 w, nw; __atomic_load(&a128, &w, 5); do nw = w + (((unsigned __int128)1 << 64) | 1); while (!__atomic_compare_exchange(&a128, &w, &nw, 1, 5, 5));
  double d, nd; __atomic_load(&dbl, &d, 5); do nd = d + 1; while (!__atomic_compare_exchange(&dbl, &d, &nd, 1, 5, 5));
  struct three t3, n3; __atomic_load(&a3, &t3, 5); do { n3 = t3; if (!++n3.c[0]) if (!++n3.c[1]) n3.c[2]++; } while (!__atomic_compare_exchange(&a3, &t3, &n3, 1, 5, 5));
  struct big bb, nb; __atomic_load(&abig, &bb, 5); do { nb.x = bb.x + 1; nb.y = bb.y + 2; nb.z = bb.z + 3; } while (!__atomic_compare_exchange(&abig, &bb, &nb, 1, 5, 5));
  __sync_fetch_and_xor(&fl, 1u << (long)a); while (atomic_flag_test_and_set(&flag)) ; guarded++; atomic_flag_clear(&flag); } return 0; }
static atomic_int stopc; static volatile unsigned long computed;
static void *compute(void *a) { while (!atomic_load_explicit(&stopc, memory_order_relaxed)) computed++; return 0; }
static void *tick(void *a) { for (int i = 0; i < 100; i++) { pthread_mutex_lock(&M); pthread_mutex_unlock(&M); usleep(500); } return (void *)100; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(85); static pthread_t t[300]; void *r; long wrong = 0; pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 128 * 1024);
  pthread_barrier_init(&B, 0, 301); int made = 0; for (; made < 300; made++) if (pthread_create(&t[made], &at, stand, (void *)(long)made)) break; printf("300 alive together: %d\n", made); if (made < 300) return 1; pthread_barrier_wait(&B);
  for (int i = 0; i < 300; i++) { pthread_join(t[i], &r); wrong += (long)r; } printf("wrong %ld, main tls %ld\n", wrong, tls);
  for (int k = 0; k < 4; k++) pthread_create(&t[k], 0, prod, (void *)(long)k); for (int k = 4; k < 8; k++) pthread_create(&t[k], 0, cons, 0); long items = 0; for (int k = 0; k < 8; k++) { pthread_join(t[k], &r); if (k >= 4) items += (long)r; }
  printf("items %ld sum right %d\n", items, total == (long long)N * (N - 1) / 2);
  for (long i = 0; i < 8; i++) pthread_create(&t[i], 0, atom, (void *)i); for (int i = 0; i < 8; i++) pthread_join(t[i], 0);
  printf("a8 %d a16 %d a32 %u a64 %llu cas %llu\n", a8, a16, a32, (unsigned long long)a64, (unsigned long long)cas);
  printf("a128 %llu %llu dbl %.0f a3 %d big %ld %ld %ld flag %ld xor %u\n", (unsigned long long)(a128 >> 64), (unsigned long long)a128, dbl, (unsigned char)a3.c[0] + 256 * (unsigned char)a3.c[1] + 65536 * (unsigned char)a3.c[2], abig.x, abig.y, abig.z, guarded, fl);
  pthread_create(&t[0], 0, compute, 0); for (int i = 1; i < 5; i++) pthread_create(&t[i], 0, tick, 0); long ticks = 0; for (int i = 1; i < 5; i++) { pthread_join(t[i], &r); ticks += (long)r; }
  unsigned long c0 = computed; usleep(20000); printf("others finished beside a computing thread: %ld, it computed %d\n", ticks, c0 > 0); stopc = 1; pthread_join(t[0], 0); puts("stopped by a flag");
  return 0;
}
