// The C11 threads of <threads.h>.
// covers: f:call_once f:cnd_broadcast f:cnd_destroy f:cnd_init f:cnd_signal f:cnd_timedwait f:cnd_wait f:mtx_destroy f:mtx_init f:mtx_lock f:mtx_timedlock f:mtx_trylock f:mtx_unlock
// covers: f:thrd_create f:thrd_current f:thrd_detach f:thrd_equal f:thrd_exit f:thrd_join f:thrd_sleep f:thrd_yield f:tss_create f:tss_delete f:tss_get f:tss_set
#include <threads.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
static const char *E(int e) { return e == thrd_success ? "success" : e == thrd_busy ? "busy" : e == thrd_error ? "error" : e == thrd_nomem ? "nomem" : e == thrd_timedout ? "timedout" : "?"; }
#define P(l, x) printf(l " %s\n", E(x))
static mtx_t M; static cnd_t C, D; static once_flag once = ONCE_FLAG_INIT; static int inits, waiting, go, woke; static _Atomic int dtors, rounds; /* counted by many exiting threads at once */ static tss_t k, k2; static thrd_t seen; static volatile int ran;
static void init(void) { thrd_sleep(&(struct timespec){ 0, 20000000 }, 0); inits++; }
static int f(void *a) { seen = thrd_current(); call_once(&once, init); return (int)(long)a + 1 + inits * 100; }
static void deep(void) { thrd_exit(-7); }
static int ex(void *a) { deep(); return 0; }
static int waiter(void *a) { mtx_lock(&M); waiting++; cnd_signal(&D); while (!go) cnd_wait(&C, &M); go--; woke++; cnd_signal(&D); mtx_unlock(&M); return 0; }
static void dtor(void *v) { dtors++; }
static void redo(void *v) { rounds++; tss_set(k2, v); }
static int tsser(void *a) { if (tss_get(k)) return 1; tss_set(k, a); tss_set(k2, a); thrd_yield(); return tss_get(k) != a; }
static int tryer(void *a) { int r = mtx_trylock(&M); if (r == thrd_success) mtx_unlock(&M); return r; }
static int timeder(void *a) { struct timespec t; timespec_get(&t, TIME_UTC); t.tv_nsec += 40000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; } return mtx_timedlock(&M, &t); }
static tss_t gone; static volatile int set_it, deleted;
static int holder(void *a) { tss_set(gone, a); set_it = 1; while (!deleted) thrd_yield(); return 0; }
static int det(void *a) { ran = 1; return 0; }
static int in(thrd_start_t g) { thrd_t t; int r = 99; thrd_create(&t, g, 0); thrd_join(t, &r); return r; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(20); thrd_t t[32]; int r = 0;
  P("create", thrd_create(&t[0], f, (void *)4L)); P("join", thrd_join(t[0], &r)); printf("result %d same id %d not main %d\n", r, !!thrd_equal(seen, t[0]), !thrd_equal(t[0], thrd_current()));
  printf("current equals current %d\n", !!thrd_equal(thrd_current(), thrd_current()));
  { int (*volatile same)(thrd_t, thrd_t) = thrd_equal; printf("by address: same %d, other %d\n", !!same(t[0], t[0]), !!same(t[0], thrd_current())); }
  for (int i = 0; i < 16; i++) thrd_create(&t[i], f, 0); int all = 0; for (int i = 0; i < 16; i++) { thrd_join(t[i], &r); all += r == 101; } printf("call_once ran %d, seen by %d of 16\n", inits, all);
  thrd_create(&t[0], ex, 0); thrd_join(t[0], &r); printf("exit code %d\n", r);
  P("detach", (thrd_create(&t[0], det, 0), thrd_detach(t[0]))); while (!ran) thrd_yield(); puts("detached ran");
  P("plain init", mtx_init(&M, mtx_plain)); P("lock", mtx_lock(&M)); P("other trylock", in(tryer)); P("unlock", mtx_unlock(&M)); P("trylock free", mtx_trylock(&M)); mtx_unlock(&M); mtx_destroy(&M);
  P("timed init", mtx_init(&M, mtx_timed)); mtx_lock(&M); P("other timedlock", in(timeder)); mtx_unlock(&M); P("free timedlock", in(timeder)); mtx_destroy(&M);
  P("recursive init", mtx_init(&M, mtx_plain | mtx_recursive)); P("lock", mtx_lock(&M)); P("relock", mtx_lock(&M)); P("try", mtx_trylock(&M)); mtx_unlock(&M); mtx_unlock(&M); P("other while held once", in(tryer)); P("unlock", mtx_unlock(&M)); P("other now", in(tryer)); mtx_destroy(&M);
  P("timed recursive init", mtx_init(&M, mtx_timed | mtx_recursive)); mtx_destroy(&M);
  mtx_init(&M, mtx_plain); P("cnd init", cnd_init(&C)); cnd_init(&D);
  mtx_lock(&M); struct timespec ts; timespec_get(&ts, TIME_UTC); ts.tv_nsec += 100000000; if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; } int x; do x = cnd_timedwait(&C, &M, &ts); while (x == thrd_success); P("cnd_timedwait", x); P("still locked", in(tryer));
  for (int i = 0; i < 8; i++) thrd_create(&t[i], waiter, 0); while (waiting < 8) cnd_wait(&D, &M);
  go = 1; P("signal", cnd_signal(&C)); while (woke < 1) cnd_wait(&D, &M); printf("one woke %d\n", woke);
  go = 7; P("broadcast", cnd_broadcast(&C)); while (woke < 8) cnd_wait(&D, &M); mtx_unlock(&M); for (int i = 0; i < 8; i++) thrd_join(t[i], 0); printf("all woke %d\n", woke); cnd_destroy(&C); cnd_destroy(&D); mtx_destroy(&M);
  P("tss create", tss_create(&k, dtor)); tss_create(&k2, redo); P("set", tss_set(k, (void *)5)); printf("get %ld\n", (long)tss_get(k));
  int bad = 0; for (int i = 0; i < 8; i++) thrd_create(&t[i], tsser, (void *)(long)(i + 9)); for (int i = 0; i < 8; i++) { thrd_join(t[i], &r); bad += r; } printf("wrong %d destructors %d rounds %d main keeps %ld\n", bad, (int)dtors, (int)rounds, (long)tss_get(k));
  { thrd_t h; int before = dtors; tss_create(&gone, dtor); thrd_create(&h, holder, (void *)1); while (!set_it) thrd_yield(); tss_delete(gone); deleted = 1; thrd_join(h, 0); printf("a deleted key runs no destructor %d\n", dtors == before); }
  tss_delete(k); tss_delete(k2); printf("after delete main destructors %d\n", (int)dtors);
  struct timespec d = { 0, 60000000 }, rem = { 9, 9 }, s, e; timespec_get(&s, TIME_UTC); r = thrd_sleep(&d, &rem); timespec_get(&e, TIME_UTC); long ms = (e.tv_sec - s.tv_sec) * 1000 + (e.tv_nsec - s.tv_nsec) / 1000000; printf("sleep %d, long enough %d\n", r, ms >= 55);
  r = thrd_sleep(&(struct timespec){ 0, -1 }, 0); printf("sleep bad negative and not -1 %d\n", r < 0 && r != -1);
  thrd_yield(); puts("yield returns");
  return 0;
}
