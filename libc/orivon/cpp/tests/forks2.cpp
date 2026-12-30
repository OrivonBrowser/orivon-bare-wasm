// build: fork
// flags: -std=c++20
// limit: 240
// covers:
#include <cstdio>
#include <cstdlib>
#include <future>
#include <iostream>
#include <mutex>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <atomic>
#include <memory>
#include <functional>
#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
struct Noisy { std::string n; Noisy(const char *n) : n(n) {} ~Noisy() { SAY("gone %s", n.c_str()); } };
static Noisy st("static");
static int wait_for(pid_t p) { int s; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 128 + WTERMSIG(s); }
struct V { virtual int f() { pid_t p = fork(); if (!p) _exit(11); return wait_for(p); } };

int main() {
  thread_local Noisy tl("main tl");
  std::cout << "buffered before fork; ";
  std::cout.flush();
  if (pid_t p = fork(); !p) { std::cout << "child says" << std::endl; st.n = "static (child)"; exit(3); } else SAY("child %d", wait_for(p));
  // from a virtual call, a std::function, a lambda deep in templates
  V v; SAY("virtual %d", v.f());
  std::function<int(int)> rec = [&](int d) -> int { if (d) return rec(d - 1); pid_t p = fork(); if (!p) _exit(12); return wait_for(p); };
  SAY("deep %d", rec(200));
  // threads alive at fork, child makes its own
  std::atomic<bool> stop{false}; std::vector<std::thread> t; std::mutex m;
  for (int i = 0; i < 4; i++) t.emplace_back([&] { while (!stop) { std::lock_guard l(m); auto x = std::make_unique<std::string>(100, 'a'); } });
  for (int i = 0; i < 5; i++) {
    if (pid_t p = fork(); !p) { auto s = std::make_unique<std::string>(1000, 'b'); std::thread u([&] { s->append("c"); }); u.join(); auto f = std::async(std::launch::async, [&] { return (int)s->size(); }); _exit(f.get() == 1001 ? 0 : 1); }
    else SAY("fork %d with threads: child %d", i, wait_for(p));
  }
  stop = true; for (auto &x : t) x.join();
  // fork from a thread; child is that thread only and may exit normally
  std::thread([] { thread_local Noisy w("worker tl"); if (pid_t p = fork(); !p) { SAY("child of thread"); _exit(5); } else SAY("child of thread ended %d", wait_for(p)); }).join();
  SAY("end");
}
