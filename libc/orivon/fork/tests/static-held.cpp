// build: fork
// flags: -std=c++20
// limit: 60
// linux: no, a child there waits for ever for a static object that a thread it has not was making
// fork() while another thread makes the static object of a function: the child makes it, once, whichever of its threads look at it;
// while one that the forking thread itself is making is waited for by the child's other threads.
// covers: f:fork
#include <atomic>
#include <chrono>
#include <cstdio>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

static std::atomic<int> inside{0}, runs{0}, outer{0};
static int ended(pid_t pid) { int s = 0; if (waitpid(pid, &s, 0) != pid || pid < 0) return 99; return WIFEXITED(s) ? WEXITSTATUS(s) : 128 + WTERMSIG(s); }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static int slow() { static int value = [] { runs++; inside = 1; nap(400); return 5; }(); return value; }

int main() {
  setvbuf(stdout, 0, _IOLBF, 0);
  std::thread t([] { slow(); });
  while (!inside) std::this_thread::yield();
  static pid_t child = -1;
  auto mine = []() -> int {
    static int value = [] {
      outer++;
      child = fork();
      if (!child) {
        alarm(20);
        // Another's, looked at while this thread's own is not ended: started over once it is.
        std::thread([] { if (slow() != 5) _exit(9); }).detach();
      }
      nap(100);
      return 7;
    }();
    return value;
  };
  if (mine() != 7) return 1;
  if (!child) {
    std::vector<std::thread> more;
    for (int i = 0; i < 4; i++) more.emplace_back([&] { if (slow() != 5 || mine() != 7) _exit(8); });
    for (auto &m : more) m.join();
    _exit(runs == 2 && outer == 1 ? 0 : 1);
  }
  printf("child %d\n", ended(child));
  t.join();
  printf("made %d time here\n", (int)runs);
}
