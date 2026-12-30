// build: eh
// flags: -std=c++20
// limit: 240
// covers: f:pthread_exit
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <mutex>
#include <pthread.h>
#include <thread>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
struct Noisy { const char *n; Noisy(const char *n) : n(n) { SAY("made %s", n); } ~Noisy() { SAY("gone %s", n); } };
static Noisy first("static first");
thread_local Noisy *unused;
static void tls_touch(const char *a, const char *b) { thread_local Noisy x(a); thread_local Noisy y(b); }
__attribute__((constructor)) static void ctor() { puts("constructor"); }
static void *exits(void *) { thread_local Noisy t("tl of pthread_exit thread"); pthread_exit((void *)7); }
static void *cancelled(void *) { for (;;) usleep(1000); }
static void key_dtor(void *v) { SAY("key destructor %s", (char *)v); }

int main(int argc, char **) {
  std::thread([] { tls_touch("tl a", "tl b"); SAY("body ends"); }).join();
  SAY("joined");
  pthread_key_t k; pthread_key_create(&k, key_dtor);
  std::thread([&] { pthread_setspecific(k, "value"); thread_local Noisy t("tl beside key"); }).join();

  std::promise<int> pr; auto fu = pr.get_future();
  std::thread d([p = std::move(pr)]() mutable { p.set_value_at_thread_exit(5); thread_local Noisy t("tl before future ready"); });
  d.detach(); SAY("got %d", fu.get());

  static std::mutex m; static std::condition_variable cv; static bool done = false;
  std::thread([] { std::unique_lock<std::mutex> l(m); done = true; std::notify_all_at_thread_exit(cv, std::move(l)); thread_local Noisy t("tl before notify"); }).detach();
  { std::unique_lock<std::mutex> l(m); cv.wait(l, [] { return done; }); SAY("notified"); }

  pthread_t t; void *r; pthread_create(&t, 0, exits, 0); pthread_join(t, &r); SAY("returned %ld", (long)r);
  pthread_create(&t, 0, cancelled, 0); usleep(20000); pthread_cancel(t); pthread_join(t, &r); SAY("cancelled %d", r == PTHREAD_CANCELED);

  tls_touch("main tl a", "main tl b");
  static Noisy last("static last");
  atexit([] { puts("atexit"); });
  Noisy local("local of main");
  if (argc == 1) exit(0);
}
