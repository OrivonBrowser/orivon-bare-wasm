// Threads and futexes by hand: ids, join, exit, signals to a thread, wait and wake, and the 512 a program may have, fewer where the tab has no room.
// linux: no, calls the WASIX imports by hand
// limit: 90
// covers: w:thread_join w:thread_exit w:thread_signal w:futex_wait w:futex_wake w:futex_wake_all w:thread_spawn_v2
#include "w.h"
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <wasi/api_wasix.h>

static uint64_t now (void) { uint64_t t; w_clock_time_get(1, 1, P(&t)); return t; }
static _Atomic uint32_t fut, tid_seen, done_flag, woken_count, waiting;
static __wasi_option_timestamp_t none, ms50, forever;

static void *exits (void *arg) { uint32_t t = 0; w_thread_id(P(&t)); tid_seen = t; w_thread_sleep(30000000); done_flag = 1; w_thread_exit(0); return 0; }

static void joins (void) {
  pthread_t th; uint32_t me = 0; w_thread_id(P(&me));
  CHK("join nothing", w_thread_join(99999), 0);
  CHK("create", pthread_create(&th, 0, exits, 0), 0);
  while (!tid_seen) w_thread_sleep(1000000);
  CHKT("its own id", tid_seen != me && tid_seen > 0);
  uint64_t t = now(); CHK("join", w_thread_join(tid_seen), 0); CHKT("waited for the exit", done_flag == 1); (void)t;
  CHK("join again", w_thread_join(tid_seen), 0);
}

static void *waiter (void *arg) {
  uint8_t woke = 9; atomic_fetch_add(&waiting, 1);
  int e = w_futex_wait(P(&fut), 1, P(&none), P(&woke));
  if (e == 0 && woke == 1) atomic_fetch_add(&woken_count, 1);
  return 0;
}

static void futexes (void) {
  uint8_t woke = 9; fut = 1;
  CHK("value differs", w_futex_wait(P(&fut), 2, P(&none), P(&woke)), 0); CHK("answers at once", woke, 1);
  uint64_t t = now(); CHK("timeout", w_futex_wait(P(&fut), 1, P(&ms50), P(&woke)), 0); CHK("not woken", woke, 0); CHKT("after 50 ms", now() - t >= 45000000);
  t = now(); __wasi_option_timestamp_t zero = { .tag = __WASI_OPTION_SOME }; CHK("zero timeout", w_futex_wait(P(&fut), 1, P(&zero), P(&woke)), 0); CHK("not woken at once", woke, 0); CHKT("at once", now() - t < 500000000);
  CHK("wake with nobody", w_futex_wake(P(&fut), P(&woke)), 0);
  CHK("wake all with nobody", w_futex_wake_all(P(&fut), P(&woke)), 0);
  CHKF("wait futex past end", w_futex_wait(BADP, 0, P(&none), P(&woke)));
  CHKF("wait timeout past end", w_futex_wait(P(&fut), 1, BADP, P(&woke)));
  CHKF("wait result past end", w_futex_wait(P(&fut), 2, P(&none), BADP));
  CHKF("wake result past end", w_futex_wake(P(&fut), BADP));
  CHKF("wake all result past end", w_futex_wake_all(P(&fut), BADP));
  pthread_t th[4];
  for (int i = 0; i < 4; i++) pthread_create(&th[i], 0, waiter, 0);
  while (waiting < 4) w_thread_sleep(1000000);
  w_thread_sleep(50000000);
  CHK("none woken before", woken_count, 0);
  CHK("wake one", w_futex_wake(P(&fut), P(&woke)), 0); CHK("says woke", woke, 1);
  w_thread_sleep(100000000); CHK("one woke", woken_count, 1);
  CHK("wake all", w_futex_wake_all(P(&fut), P(&woke)), 0); CHK("says woke all", woke, 1);
  for (int i = 0; i < 4; i++) pthread_join(th[i], 0);
  CHK("all woke", woken_count, 4);
}

static _Atomic uint32_t handled_in, handled_count;
static void on (int sig) { uint32_t t = 0; w_thread_id(P(&t)); handled_in = t; handled_count++; (void)sig; }
static void *sleeper (void *arg) { uint32_t t = 0; w_thread_id(P(&t)); tid_seen = t; while (!done_flag) w_thread_sleep(10000000); return 0; }

static void signals (void) {
  struct sigaction sa = { .sa_handler = on }; sigaction(SIGUSR1, &sa, 0);
  pthread_t th; tid_seen = 0; done_flag = 0; pthread_create(&th, 0, sleeper, 0);
  while (!tid_seen) w_thread_sleep(1000000);
  CHK("thread_signal", w_thread_signal(tid_seen, 10), 0);
  for (int i = 0; i < 100 && !handled_count; i++) w_thread_sleep(10000000);
  CHK("handled once", handled_count, 1); CHK("in that thread", handled_in, tid_seen);
  CHK("probe", w_thread_signal(tid_seen, 0), 0);
  CHK("bad signal", w_thread_signal(tid_seen, 100), ERR(INVAL));
  { int e = w_thread_signal(99999, 10); CHKT("no such thread, as under Wasmer", e == 0 || e == ERR(SRCH)); }
  done_flag = 1; pthread_join(th, 0);
}

static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
static void *idle (void *arg) { pthread_mutex_lock(&gate); pthread_mutex_unlock(&gate); return 0; }

static void many (void) {
  static pthread_t th[600]; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 65536);
  pthread_mutex_lock(&gate);
  int n = 0, e = 0;
  for (; n < 600; n++) if ((e = pthread_create(&th[n], &a, idle, 0))) break;
  CHK("some hundreds at once, then EAGAIN", e, EAGAIN); CHKT("300 to 512, the first one included", n >= 299 && n <= 511);
  pthread_mutex_unlock(&gate);
  for (int i = 0; i < n; i++) pthread_join(th[i], 0);
  pthread_t again; CHK("room again", pthread_create(&again, 0, idle, 0), 0); pthread_join(again, 0);
}

int main (void) {
  none.tag = __WASI_OPTION_NONE; ms50.tag = __WASI_OPTION_SOME; ms50.u.some = 50000000;
  CHKF("spawn args past end", w_thread_spawn_v2(BADP, P(&scrap)));
  joins(); futexes(); signals(); many(); done(); return 0;
}
