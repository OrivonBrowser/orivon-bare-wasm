// build: fork
// A fork made inside the initialiser of a static object, while another thread is inside a std::call_once: the child, which has the
// forking thread alone, ends the one it is in and runs the other again. A thread the child starts waits for the first.
// covers: f:fork
#include <atomic>
#include <cstdio>
#include <mutex>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

static std::atomic<int> inside{0}, leave{0};
static std::once_flag once;
static int runs, child;

static void held() {
  runs++;
  inside = 1;
  while (!leave) usleep(1000);
}

struct Forks;
static Forks &object();

struct Forks {
  int value;
  Forks() : value(1) {
    child = fork();
    if (child) return;
    leave = 1;
    std::call_once(once, held);
    std::printf("child: the other thread's was run again, runs %d\n", runs);
    std::thread late([] { std::printf("child: a thread that waited for the object finds %d\n", object().value); std::fflush(stdout); });
    usleep(50000);
    value = 2;
    late.detach();
  }
};
static Forks &object() { static Forks one; return one; }

int main() {
  std::thread other([] { std::call_once(once, held); });
  while (!inside) usleep(1000);
  int value = object().value;
  if (!child) {
    usleep(300000);
    std::printf("child: the object is %d\n", value);
    std::fflush(stdout);
    _exit(4);
  }
  leave = 1;
  other.join();
  int status;
  waitpid(child, &status, 0);
  std::printf("parent: the object is %d, runs %d, the child ended with %d\n", value, runs, WEXITSTATUS(status));
  return 0;
}
