// Starting, ending and naming threads, and every attribute.
// covers: f:pthread_create f:pthread_join f:pthread_detach f:pthread_exit f:pthread_self f:pthread_equal f:pthread_tryjoin_np f:pthread_timedjoin_np
// covers: f:pthread_attr_init f:pthread_attr_destroy f:pthread_attr_getdetachstate f:pthread_attr_setdetachstate f:pthread_attr_getguardsize f:pthread_attr_setguardsize
// covers: f:pthread_attr_getstack f:pthread_attr_setstack f:pthread_attr_getstacksize f:pthread_attr_setstacksize f:pthread_attr_getscope f:pthread_attr_setscope
// covers: f:pthread_attr_getinheritsched f:pthread_attr_setinheritsched f:pthread_attr_setschedparam f:pthread_attr_getschedparam f:pthread_attr_setschedpolicy f:pthread_attr_getschedpolicy
// covers: f:pthread_getattr_default_np f:pthread_setattr_default_np f:pthread_getconcurrency f:pthread_setconcurrency
// covers: f:pthread_getschedparam f:pthread_setschedparam f:pthread_setschedprio b:35 b:36
#include <pthread.h>
#include <sched.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static const char *E(int e) { switch (e) { case 0: return "0"; case EINVAL: return "EINVAL"; case EBUSY: return "EBUSY"; case EPERM: return "EPERM"; case ETIMEDOUT: return "ETIMEDOUT"; case EDEADLK: return "EDEADLK"; case EAGAIN: return "EAGAIN"; case ESRCH: return "ESRCH"; case ENOTSUP: return "ENOTSUP"; } static char b[16]; sprintf(b, "errno%d", e); return b; }
#define P(l, x) printf(l " %s\n", E(x))
static pthread_t seen; static volatile int go, done;
static void *ret(void *a) { seen = pthread_self(); return (char *)a + 1; }
static void *waits(void *a) { while (!go) usleep(1000); done++; return (void *)5; }
static void deep(void *a) { pthread_exit(a); }
static void *exits(void *a) { deep(a); return 0; }
static int depth(int n, int want) { volatile char pad[4096]; pad[0] = n; pad[4095] = n; if (n >= want) return n; int r = depth(n + 1, want); return r + pad[0] - (char)n; }
static void *recurse(void *a) { return (void *)(long)depth(0, (long)a); }
static void *big_frame(void *a) { volatile char x[60 * 1024 * 1024]; for (long i = 0; i < (long)sizeof x; i += 4096) x[i] = i >> 12; long s = 0; for (long i = 0; i < (long)sizeof x; i += 4096) s += x[i] == (char)(i >> 12); return (void *)s; }
static void *joinself(void *a) { void *r; return (void *)(long)pthread_join(pthread_self(), &r); }
static void *onstack(void *a) { char here; char *lo = a; return (void *)(long)(&here >= lo && &here < lo + 262144); }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(40); pthread_t t, u; void *r = 0;
  P("create", pthread_create(&t, 0, ret, (void *)41L)); P("join", pthread_join(t, &r)); printf("value %ld same id %d, not main %d\n", (long)r, !!pthread_equal(seen, t), !pthread_equal(t, pthread_self()));
  { int (*volatile same)(pthread_t, pthread_t) = pthread_equal; printf("self equals self %d, not a joined one %d\n", !!same(pthread_self(), pthread_self()), !same(t, pthread_self())); }
  P("create for null join", pthread_create(&t, 0, ret, 0)); P("join no value", pthread_join(t, 0));
  P("exit create", pthread_create(&t, 0, exits, (void *)77L)); pthread_join(t, &r); printf("from a nested call %ld\n", (long)r);
  P("join self", pthread_join(pthread_self(), &r)); pthread_create(&t, 0, joinself, 0); pthread_join(t, &r); P("thread joins self", (int)(long)r);
  go = 0; pthread_create(&t, 0, waits, 0); P("tryjoin running", pthread_tryjoin_np(t, &r));
  struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_nsec += 50000000; if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
  P("timedjoin running", pthread_timedjoin_np(t, &r, &ts));
  go = 1; r = 0; int k = 0; while (pthread_tryjoin_np(t, &r) == EBUSY && k++ < 3000) usleep(1000); printf("tryjoin got %ld\n", (long)r);
  go = 1; pthread_create(&t, 0, waits, 0); clock_gettime(CLOCK_REALTIME, &ts); ts.tv_sec += 5; r = 0; P("timedjoin", pthread_timedjoin_np(t, &r, &ts)); printf("timedjoin got %ld\n", (long)r);
  printf("== detach\n"); go = 0; done = 0; pthread_create(&t, 0, waits, 0); P("detach running", pthread_detach(t)); P("join detached", pthread_join(t, &r)); go = 1; while (done < 1) usleep(1000);
  go = 1; done = 0; pthread_create(&t, 0, waits, 0); while (done < 1) usleep(1000); usleep(20000); P("detach ended", pthread_detach(t));
  { pthread_attr_t a; int v = -1; pthread_attr_init(&a); P("setdetachstate", pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED)); pthread_attr_getdetachstate(&a, &v); printf("detached %d\n", v == PTHREAD_CREATE_DETACHED);
    go = 0; done = 0; P("create detached", pthread_create(&t, &a, waits, 0)); P("join it", pthread_join(t, &r)); go = 1; while (done < 1) usleep(1000);
    P("bad detachstate", pthread_attr_setdetachstate(&a, 9)); pthread_attr_destroy(&a); }
  for (int i = 0; i < 500; i++) { pthread_t x; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setdetachstate(&a, 1); int e; int tries = 0; while ((e = pthread_create(&x, &a, ret, 0)) == EAGAIN && tries++ < 5000) usleep(1000); if (e) { printf("detached %d failed %s\n", i, E(e)); return 1; } pthread_attr_destroy(&a); }
  puts("500 detached threads started");
  for (int i = 0; i < 500; i++) { if (pthread_create(&t, 0, ret, (void *)(long)i) || pthread_join(t, &r) || (long)r != i + 1) { printf("round %d wrong\n", i); return 1; } }
  puts("500 start and join");
  printf("== attributes\n");
  { pthread_attr_t a; size_t sz = 0, g = 0; void *addr = 0; int v = -1; struct sched_param sp = { 5 };
    P("init", pthread_attr_init(&a)); P("getdetach", pthread_attr_getdetachstate(&a, &v)); printf("joinable %d\n", v == 0);
    P("getguard", pthread_attr_getguardsize(&a, &g)); printf("guard is a page or more %d\n", g >= 4096);
    P("getstacksize", pthread_attr_getstacksize(&a, &sz)); printf("default at least 16K %d\n", sz >= 16384);
    P("setstacksize small", pthread_attr_setstacksize(&a, 100)); P("setstacksize", pthread_attr_setstacksize(&a, 1 << 20)); pthread_attr_getstacksize(&a, &sz); printf("kept %d\n", sz == 1 << 20);
    P("setguard", pthread_attr_setguardsize(&a, 0)); pthread_attr_getguardsize(&a, &g); printf("kept %d\n", g == 0); P("setguard 65536", pthread_attr_setguardsize(&a, 65536)); pthread_attr_getguardsize(&a, &g); printf("kept %d\n", g == 65536);
    P("getscope", pthread_attr_getscope(&a, &v)); printf("system %d\n", v == PTHREAD_SCOPE_SYSTEM);
    P("setscope system", pthread_attr_setscope(&a, PTHREAD_SCOPE_SYSTEM)); P("setscope process", pthread_attr_setscope(&a, PTHREAD_SCOPE_PROCESS)); P("setscope bad", pthread_attr_setscope(&a, 9));
    P("getinherit", pthread_attr_getinheritsched(&a, &v)); printf("inherit %d\n", v == PTHREAD_INHERIT_SCHED);
    P("setinherit", pthread_attr_setinheritsched(&a, PTHREAD_EXPLICIT_SCHED)); pthread_attr_getinheritsched(&a, &v); printf("explicit %d\n", v == PTHREAD_EXPLICIT_SCHED); P("setinherit bad", pthread_attr_setinheritsched(&a, 9));
    P("setpolicy fifo", pthread_attr_setschedpolicy(&a, SCHED_FIFO)); pthread_attr_getschedpolicy(&a, &v); printf("fifo %d\n", v == SCHED_FIFO);
    P("setparam", pthread_attr_setschedparam(&a, &sp)); struct sched_param q = { 0 }; P("getparam", pthread_attr_getschedparam(&a, &q)); printf("priority %d\n", q.sched_priority);
    P("setpolicy other", pthread_attr_setschedpolicy(&a, SCHED_OTHER)); pthread_attr_getschedpolicy(&a, &v); printf("other %d\n", v == SCHED_OTHER);
    P("destroy", pthread_attr_destroy(&a)); }
  { static char mem[262144] __attribute__((aligned(4096))); pthread_attr_t a; void *addr = 0; size_t sz = 0; pthread_attr_init(&a);
    P("setstack small", pthread_attr_setstack(&a, mem, 100)); P("setstack", pthread_attr_setstack(&a, mem, sizeof mem)); P("getstack", pthread_attr_getstack(&a, &addr, &sz)); printf("same %d %d\n", addr == mem, sz == sizeof mem);
    P("create on it", pthread_create(&t, &a, onstack, mem)); pthread_join(t, &r); printf("ran on the given stack %ld\n", (long)r); pthread_attr_destroy(&a); }
  { pthread_attr_t a, d; size_t sz; P("getattr_default", pthread_getattr_default_np(&d)); pthread_attr_getstacksize(&d, &sz); printf("default at least 80K %d\n", sz >= 81920); pthread_attr_destroy(&d);
    pthread_attr_init(&a); pthread_attr_setstacksize(&a, 6 << 20); P("setattr_default", pthread_setattr_default_np(&a)); pthread_getattr_default_np(&d); pthread_attr_getstacksize(&d, &sz); printf("default now 6M or more %d\n", sz >= 6 << 20);
    P("create with default", pthread_create(&t, 0, recurse, (void *)1200L)); pthread_join(t, &r); printf("4.8MB deep %ld\n", (long)r); pthread_attr_destroy(&a); pthread_attr_destroy(&d); }
  { pthread_attr_t a; pthread_attr_init(&a); P("64M stack", pthread_attr_setstacksize(&a, 64 << 20)); P("create", pthread_create(&t, &a, big_frame, 0)); P("join", pthread_join(t, &r)); printf("pages right %ld\n", (long)r);
    pthread_attr_destroy(&a); }

  { struct sched_param sp = { 99 }; int pol = 99; P("getschedparam", pthread_getschedparam(pthread_self(), &pol, &sp)); printf("other %d priority %d\n", pol == SCHED_OTHER, sp.sched_priority);
    sp.sched_priority = 0; P("setschedparam other", pthread_setschedparam(pthread_self(), SCHED_OTHER, &sp)); P("setschedprio 0", pthread_setschedprio(pthread_self(), 0));
    sp.sched_priority = 5; P("setschedparam other bad priority", pthread_setschedparam(pthread_self(), SCHED_OTHER, &sp)); P("setschedparam bad policy", pthread_setschedparam(pthread_self(), 77, &sp)); }
  P("setconcurrency", pthread_setconcurrency(3)); printf("getconcurrency %d\n", pthread_getconcurrency()); P("setconcurrency negative", pthread_setconcurrency(-1)); P("setconcurrency 0", pthread_setconcurrency(0));
  return 0;
}
