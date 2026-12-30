// build: eh
// covers: f:pthread_cancel
// flags: -std=c++20
// limit: 60
// Waits of the C++ library that are no cancellation points: a thread cancelled in one goes on once it has what it waited for, and ends at the next
// point that is one. Some of them are noexcept, which nothing may unwind through.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <future>
#include <latch>
#include <mutex>
#include <pthread.h>
#include <semaphore>
#include <shared_mutex>
#include <unistd.h>

struct Says { const char *name; ~Says() { printf("~%s\n", name); fflush(stdout); } };
static std::counting_semaphore<4> semaphore(0);
static std::atomic<int> word(0);
static std::latch latch(1);
static std::promise<int> promise;
static std::shared_future<int> future;
static std::shared_mutex shared;
static std::timed_mutex timed;
static const char *names[] = {"counting_semaphore", "atomic", "latch", "future", "try_acquire_for", "shared_mutex", "lock_shared", "timed_mutex", "try_lock_for"};

static void waits(long which) {
  using namespace std::chrono_literals;
  switch (which) {
    case 0: semaphore.acquire(); break;
    case 1: word.wait(0); break;
    case 2: latch.wait(); break;
    case 3: future.get(); break;
    case 4: (void)semaphore.try_acquire_for(300ms); break;
    case 5: shared.lock(); shared.unlock(); break;
    case 6: shared.lock_shared(); shared.unlock_shared(); break;
    case 7: timed.lock(); timed.unlock(); break;
    case 8: if (timed.try_lock_for(10s)) timed.unlock(); break;
  }
}
static void lets_go(long which) {
  switch (which) {
    case 0: semaphore.release(); break;
    case 1: word = 1; word.notify_all(); break;
    case 2: latch.count_down(); break;
    case 3: promise.set_value(1); break;
    case 5: case 6: shared.unlock(); break;
    case 7: case 8: timed.unlock(); break;
  }
}
static void *thread(void *arg) {
  long which = reinterpret_cast<long>(arg);
  Says s{"thread"};
  waits(which);
  printf("%s has it\n", names[which]);
  fflush(stdout);
  pthread_testcancel();
  puts("never");
  return nullptr;
}

int main() {
  future = promise.get_future().share();
  for (long i = 0; i < 9; i++) {
    if (i == 5 || i == 6) shared.lock();
    if (i == 7 || i == 8) timed.lock();
    pthread_t t;
    pthread_create(&t, nullptr, thread, reinterpret_cast<void *>(i));
    usleep(60000);
    pthread_cancel(t);
    usleep(60000);
    printf("%s is let go\n", names[i]);
    fflush(stdout);
    lets_go(i);
    void *r = nullptr;
    pthread_join(t, &r);
    printf("cancelled %d\n", r == PTHREAD_CANCELED);
  }
  printf("free again: %d %d\n", shared.try_lock(), timed.try_lock());
  shared.unlock();
  timed.unlock();
  return 0;
}
