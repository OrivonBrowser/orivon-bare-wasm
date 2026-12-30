// build: fork
// flags: -std=c++20
// limit: 120
// fork() while other threads are inside what C++ runs once: std::call_once, the static object of a function and what the C++ library
// itself makes with its first thread. No child has those threads, and none may wait for them.
// covers: f:fork
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

static int ended(pid_t pid) { int s = 0; if (waitpid(pid, &s, 0) != pid || pid < 0) return 99; return WIFEXITED(s) ? WEXITSTATUS(s) : 128 + WTERMSIG(s); }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// A program that forks as its first threads begin: each child starts one of its own.
static int as_threads_begin() {
  std::atomic<bool> stop{false};
  std::vector<std::thread> threads;
  for (int i = 0; i < 4; i++) threads.emplace_back([&] { while (!stop) std::string(100, 'a'); });
  int bad = 0;
  for (int i = 0; i < 2; i++) {
    pid_t pid = fork();
    if (!pid) { alarm(20); std::string s; std::thread([&] { s = "made"; }).join(); _exit(s == "made" ? 0 : 1); }
    if (ended(pid)) bad++;
  }
  stop = true;
  for (auto &t : threads) t.join();
  return bad;
}

struct Slow {
  int runs;
  Slow(std::atomic<int> &inside) { inside = 1; nap(300); runs = 1; }
};

int main() {
  setvbuf(stdout, 0, _IOLBF, 0);
  int bad = 0;
  for (int i = 0; i < 25; i++) { pid_t pid = fork(); if (!pid) _exit(as_threads_begin()); if (ended(pid)) bad++; }
  printf("children of a program whose threads begin: %d hang\n", bad);

  {
    static std::once_flag once;
    static std::atomic<int> inside{0}, runs{0};
    std::thread t([] { std::call_once(once, [] { runs++; inside = 1; nap(500); }); });
    while (!inside) std::this_thread::yield();
    pid_t pid = fork();
    if (!pid) {
      alarm(20);
      std::vector<std::thread> more;
      for (int i = 0; i < 4; i++) more.emplace_back([] { std::call_once(once, [] { runs++; nap(20); }); if (runs != 2) _exit(1); });
      for (auto &m : more) m.join();
      std::call_once(once, [] { runs++; });
      _exit(runs == 2 ? 0 : 2);
    }
    printf("call_once another thread was in: child %d\n", ended(pid));
    t.join();
    std::call_once(once, [] { runs++; });
    printf("and the parent ran it %d time\n", (int)runs);
  }

  // The thread that forks is the one inside: it goes on in the child, and what looks there meanwhile waits for it.
  static std::atomic<int> starts{0};
  static pid_t child = -1;
  auto slowly = []() -> int & {
    static int value = [] { starts++; child = fork(); if (!child) alarm(20); nap(100); return 7; }();
    return value;
  };
  std::thread look;
  if (slowly() != 7) puts("wrong value");
  if (!child) { int seen = 0; std::thread([&] { seen = slowly(); }).join(); _exit(seen == 7 && starts == 1 ? 0 : 1); }
  printf("fork inside a static object's initialiser: child %d, started %d time\n", ended(child), (int)starts);
  return 0;
}
