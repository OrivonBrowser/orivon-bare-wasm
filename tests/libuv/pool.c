// The thread pool: one piece of work after another needs one thread, and as many at once as there may be run side by side.
#include <stdio.h>
#include <stdlib.h>
#include <uv.h>

static uv_barrier_t together;
static uv_mutex_t lock;
static uv_thread_t seen[64];
static int threads, met, done, cancelled;

static void
note (void) {
  uv_thread_t self = uv_thread_self();
  uv_mutex_lock(&lock);
  int i = 0;
  while (i < threads && !uv_thread_equal(&seen[i], &self)) i++;
  if (i == threads) seen[threads++] = self;
  uv_mutex_unlock(&lock);
}

static void on_single (uv_work_t *req) { note(); }

static void
on_meet (uv_work_t *req) {
  note();
  uv_barrier_wait(&together); // Returns only when four run at once.
  uv_mutex_lock(&lock);
  met++;
  uv_mutex_unlock(&lock);
}

static void
on_done (uv_work_t *req, int status) {
  done++;
  if (status == UV_ECANCELED) cancelled++;
}

int
main (void) {
  uv_loop_t *loop = uv_default_loop();
  uv_work_t work[12];
  uv_mutex_init(&lock);
  uv_barrier_init(&together, 4);

  for (int i = 0; i < 20; i++) {
    uv_queue_work(loop, &work[0], on_single, on_done);
    uv_run(loop, UV_RUN_DEFAULT);
  }
  printf("20 one after another: %d done on %d thread\n", done, threads);
  int ok = done == 20 && threads == 1;

  // Twelve are queued and one is taken back, so the count of what waits has to follow; then three groups of four meet.
  done = 0;
  for (int i = 0; i < 12; i++) uv_queue_work(loop, &work[i], on_meet, on_done);
  uv_run(loop, UV_RUN_DEFAULT);
  printf("12 that meet in fours: %d met on %d threads\n", met, threads);
  ok = ok && done == 12 && met == 12 && threads == 4;

  met = done = 0;
  uv_work_t extra;
  for (int i = 0; i < 4; i++) uv_queue_work(loop, &work[i], on_meet, on_done);
  uv_queue_work(loop, &extra, on_single, on_done);
  int err = uv_cancel((uv_req_t *) &extra);
  uv_run(loop, UV_RUN_DEFAULT);
  printf("4 that meet and one taken back: %d met, %d done, cancel %s\n", met, done, err == 0 && cancelled == 1 ? "worked" : err == UV_EBUSY ? "came late" : "failed");
  ok = ok && met == 4 && done == 5 && (err == 0 || err == UV_EBUSY);

  uv_library_shutdown();
  puts(ok ? "PASS" : "FAIL");
  return !ok;
}
