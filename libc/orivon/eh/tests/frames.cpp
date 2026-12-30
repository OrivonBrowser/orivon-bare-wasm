// build: fork
// Exceptions across what is not C++ (qsort, pthread_once, a thread's start), threads with their own, and jumps.
// covers: f:pthread_join f:qsort
#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <mutex>
#include <pthread.h>
#include <stdexcept>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

static int calls;
static int compare(const void *a, const void *b) {
  if (++calls == 3) throw std::runtime_error("from qsort");
  return *static_cast<const int *>(a) - *static_cast<const int *>(b);
}
static void once_body() { if (++calls == 1) throw 11; puts("once ran"); }

static void *worker(void *given) {
  long mine = reinterpret_cast<long>(given), good = 0;
  for (int i = 0; i < 500; i++) {
    try { throw mine * 1000 + i; } catch (long v) { good += v == mine * 1000 + i; }
  }
  return reinterpret_cast<void *>(good);
}

static jmp_buf back;
struct Holder { int v; };
static void jumps() { longjmp(back, 5); }
static void throws() { throw 6; }

static void dies(const char *how, void (*body)()) {
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) { body(); _exit(0); }
  int status = 0;
  waitpid(child, &status, 0);
  printf("%s: %s %d\n", how, WIFSIGNALED(status) ? "signal" : "exit", WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status));
}
static void promise() noexcept { throws(); }

int main() {
  int numbers[] = {5, 2, 4, 1, 3};
  try { qsort(numbers, 5, sizeof(int), compare); } catch (const std::exception &e) { printf("%s\n", e.what()); }
  calls = 0;
  static std::once_flag once;
  try { std::call_once(once, once_body); } catch (int v) { printf("once threw %d\n", v); }
  std::call_once(once, once_body);

  pthread_t threads[4];
  for (long i = 0; i < 4; i++) pthread_create(&threads[i], nullptr, worker, reinterpret_cast<void *>(i));
  for (long i = 0; i < 4; i++) { void *good; pthread_join(threads[i], &good); printf("thread %ld caught %ld\n", i, reinterpret_cast<long>(good)); }

  auto later = std::async(std::launch::async, []() -> int { throw std::domain_error("in the other thread"); });
  try { later.get(); } catch (const std::domain_error &e) { printf("%s\n", e.what()); }

  // A jump inside a try, and over one.
  try {
    int got = setjmp(back);
    if (got == 0) { try { jumps(); } catch (...) { puts("no"); } }
    else { printf("jumped %d\n", got); throws(); }
  } catch (int v) { printf("then threw %d\n", v); }

  dies("nobody catches", [] { throws(); });
  dies("noexcept", [] { try { promise(); } catch (...) { puts("no"); } });
  dies("thread", [] { std::thread t(throws); t.join(); });
  dies("set_terminate", [] { std::set_terminate([] { puts("terminate handler"); fflush(stdout); _exit(3); }); throws(); });
  return 0;
}
