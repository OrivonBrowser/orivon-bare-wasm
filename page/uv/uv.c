// The loop's part of uv.h: names of errors, timers, checks, idles, work and closing. The page calls page_turn(), which is one round of libuv's loop
// with nothing to wait for: timers, what was done at once and is told later, idles, checks, closings. A turn is asked for only while there is
// something for it to do, so a page whose sockets are quiet runs nothing.

#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "page.h"
#include "uv-internal.h"

static uv_loop_t default_loop;

uv_loop_t *
uv_default_loop (void) {
  return &default_loop;
}

const char *
uv_strerror (int err) {
  switch (err) {
#define XX(name, _, words) \
  case UV_##name: \
    return words;
    UV_ERRNO_MAP(XX)
#undef XX
  }
  return "Unknown system error";
}

const char *
uv_err_name (int err) {
  switch (err) {
#define XX(name, _, __) \
  case UV_##name: \
    return #name;
    UV_ERRNO_MAP(XX)
#undef XX
  }
  return "Unknown system error";
}

int
page_error (const char *name) {
#define XX(code, _, __) \
  if (strcmp(name, #code) == 0) return UV_##code;
  UV_ERRNO_MAP(XX)
#undef XX
  return UV_UNKNOWN;
}

uint64_t
uv_hrtime (void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (uint64_t) now.tv_sec * 1000000000 + (uint64_t) now.tv_nsec;
}

// libuv keeps the time a round began at. Here a call may come from any task of the page, which began no round, so the clock is read.
uint64_t
uv_now (const uv_loop_t *loop) {
  (void) loop;
  return uv_hrtime() / 1000000;
}

uv_buf_t
uv_buf_init (char *base, unsigned int len) {
  return (uv_buf_t) {.base = base, .len = len};
}

// Work that waits for a turn.

static uv_handle_t *closing_first, **closing_last = &closing_first;
static uv_udp_send_t *sent_first, **sent_last = &sent_first;
static uv_work_t *work_first, **work_last = &work_first;
static uv_check_t *checks;
static uv_idle_t *idles;
static bool turning, woken;

static void
wake (void) {
  if (turning || woken) return;
  woken = true;
  page_wake();
}

// Timers: a binary heap by when they are due, and by who came first among equals.

static uv_timer_t **heap;
static size_t heap_length, heap_room;
static uint64_t timers_started;
static uint64_t armed; // when the page was asked to call, 0 for never

static bool
earlier (const uv_timer_t *a, const uv_timer_t *b) {
  return a->timeout < b->timeout || (a->timeout == b->timeout && a->start_id < b->start_id);
}

static void
put (uv_timer_t *timer, size_t at) {
  heap[at] = timer;
  timer->at = at;
}

static void
settle (uv_timer_t *timer, size_t at) {
  for (size_t up; at > 0 && earlier(timer, heap[up = (at - 1) / 2]); at = up) put(heap[up], at);
  for (size_t down; (down = 2 * at + 1) < heap_length; at = down) {
    if (down + 1 < heap_length && earlier(heap[down + 1], heap[down])) down++;
    if (!earlier(heap[down], timer)) break;
    put(heap[down], at);
  }
  put(timer, at);
}

// Within a turn nothing is asked: its end looks once.
static void
arm (void) {
  if (turning) return;
  if (heap_length == 0) {
    if (armed != 0) page_wake_after(-1);
    armed = 0;
    return;
  }
  // A call that comes too soon finds nothing due and asks again, which costs less than moving the page's timer for each packet.
  uint64_t due = heap[0]->timeout;
  if (armed != 0 && armed <= due) return;
  uint64_t now = uv_now(NULL);
  armed = due > now ? due : now;
  if (armed == 0) armed = 1;
  page_wake_after(due > now ? (double) (due - now) : 0);
}

int
uv_timer_init (uv_loop_t *loop, uv_timer_t *handle) {
  memset(handle, 0, sizeof(*handle));
  handle->loop = loop;
  handle->type = UV_TIMER;
  return 0;
}

int
uv_timer_start (uv_timer_t *handle, uv_timer_cb cb, uint64_t timeout, uint64_t repeat) {
  if ((handle->flags & PAGE_UV_CLOSING) || cb == NULL) return UV_EINVAL;
  uv_timer_stop(handle);

  if (heap_length == heap_room) {
    size_t room = heap_room == 0 ? 64 : heap_room * 2;
    uv_timer_t **grown = realloc(heap, room * sizeof(*heap));
    if (grown == NULL) return UV_ENOMEM;
    heap = grown;
    heap_room = room;
  }

  handle->timer_cb = cb;
  handle->timeout = uv_now(handle->loop) + timeout;
  handle->repeat = repeat;
  handle->start_id = timers_started++;
  handle->flags |= PAGE_UV_ACTIVE;
  settle(handle, heap_length++);
  arm();
  return 0;
}

int
uv_timer_stop (uv_timer_t *handle) {
  if (!(handle->flags & PAGE_UV_ACTIVE)) return 0;
  handle->flags &= ~PAGE_UV_ACTIVE;
  uv_timer_t *last = heap[--heap_length];
  if (last != handle) settle(last, handle->at);
  arm();
  return 0;
}

static void
run_timers (void) {
  uint64_t now = uv_now(NULL);
  while (heap_length > 0 && heap[0]->timeout <= now) {
    uv_timer_t *timer = heap[0];
    uv_timer_stop(timer);
    if (timer->repeat > 0) uv_timer_start(timer, timer->timer_cb, timer->repeat, timer->repeat);
    timer->timer_cb(timer);
  }
}

// Checks and idles. A round runs those that are active when it begins and still are when their turn comes; one that is stopped by another is stepped over.

static uv_check_t *next_check;
static uv_idle_t *next_idle;

#define PAGE_UV_PHASE(name, list, next_one, after_start) \
  int uv_##name##_init (uv_loop_t *loop, uv_##name##_t *handle) { \
    memset(handle, 0, sizeof(*handle)); \
    handle->loop = loop; \
    handle->type = PAGE_UV_TYPE_##name; \
    return 0; \
  } \
\
  int uv_##name##_start (uv_##name##_t *handle, uv_##name##_cb cb) { \
    if (handle->flags & PAGE_UV_ACTIVE) return 0; \
    if ((handle->flags & PAGE_UV_CLOSING) || cb == NULL) return UV_EINVAL; \
    handle->name##_cb = cb; \
    handle->flags |= PAGE_UV_ACTIVE; \
    handle->prev = NULL; \
    handle->next = list; \
    if (list != NULL) list->prev = handle; \
    list = handle; \
    after_start; \
    return 0; \
  } \
\
  int uv_##name##_stop (uv_##name##_t *handle) { \
    if (!(handle->flags & PAGE_UV_ACTIVE)) return 0; \
    handle->flags &= ~PAGE_UV_ACTIVE; \
    if (next_one == handle) next_one = handle->next; \
    if (handle->prev != NULL) handle->prev->next = handle->next; \
    else list = handle->next; \
    if (handle->next != NULL) handle->next->prev = handle->prev; \
    return 0; \
  } \
\
  static void run_##name##s (void) { \
    for (uv_##name##_t *handle = list; handle != NULL; handle = next_one) { \
      next_one = handle->next; \
      handle->name##_cb(handle); \
    } \
    next_one = NULL; \
  }

#define PAGE_UV_TYPE_check UV_CHECK
#define PAGE_UV_TYPE_idle  UV_IDLE

PAGE_UV_PHASE(check, checks, next_check, )
// An idle handle is what keeps libuv from waiting.
PAGE_UV_PHASE(idle, idles, next_idle, wake())

// A datagram leaves at once (udp.c), and whoever sent it with a request hears of it in a turn.
void
page_uv_sent (uv_udp_send_t *req) {
  req->next = NULL;
  *sent_last = req;
  sent_last = &req->next;
  wake();
}

static void
run_sent (void) {
  uv_udp_send_t *req = sent_first;
  sent_first = NULL;
  sent_last = &sent_first;
  while (req != NULL) {
    uv_udp_send_t *next = req->next;
    if (req->cb != NULL) req->cb(req, req->status);
    req = next;
  }
}

// There is no other thread: work is done in a turn, one request in each, so that what the page does comes between.
int
uv_queue_work (uv_loop_t *loop, uv_work_t *req, uv_work_cb work_cb, uv_after_work_cb after_work_cb) {
  if (work_cb == NULL) return UV_EINVAL;
  req->loop = loop;
  req->work_cb = work_cb;
  req->after_work_cb = after_work_cb;
  req->next = NULL;
  *work_last = req;
  work_last = &req->next;
  wake();
  return 0;
}

static void
run_work (void) {
  uv_work_t *req = work_first;
  if (req == NULL) return;
  work_first = req->next;
  if (work_first == NULL) work_last = &work_first;
  req->work_cb(req);
  if (req->after_work_cb != NULL) req->after_work_cb(req, 0);
}

int
uv_is_active (const uv_handle_t *handle) {
  return (handle->flags & PAGE_UV_ACTIVE) != 0;
}

void
uv_close (uv_handle_t *handle, uv_close_cb close_cb) {
  assert(!(handle->flags & PAGE_UV_CLOSING));
  switch (handle->type) {
  case UV_CHECK:
    uv_check_stop((uv_check_t *) handle);
    break;
  case UV_IDLE:
    uv_idle_stop((uv_idle_t *) handle);
    break;
  case UV_TIMER:
    uv_timer_stop((uv_timer_t *) handle);
    break;
  case UV_UDP:
    page_uv_udp_close((uv_udp_t *) handle);
    break;
  default:
    abort();
  }
  handle->flags |= PAGE_UV_CLOSING;
  handle->close_cb = close_cb;
  handle->next_closing = NULL;
  *closing_last = handle;
  closing_last = &handle->next_closing;
  wake();
}

static void
run_closing (void) {
  uv_handle_t *handle = closing_first;
  closing_first = NULL;
  closing_last = &closing_first;
  while (handle != NULL) {
    uv_handle_t *next = handle->next_closing;
    if (handle->close_cb != NULL) handle->close_cb(handle);
    handle = next;
  }
}

void
page_turn (bool after) {
  assert(!turning);
  // The page may call a little before the time it was asked for.
  if (after) armed = 0;
  else woken = false;
  turning = true;
  run_timers();
  run_sent();
  run_idles();
  run_work();
  run_checks();
  run_closing();
  turning = false;
  if (closing_first != NULL || sent_first != NULL || work_first != NULL || idles != NULL) wake();
  arm();
}
