// build: fork
// covers: f:fork f:pthread_exit f:pthread_cancel
// limit: 60
// The end of a thread unwinds its stack in a program that forks: in the parent, in the child a thread made, whose only thread it is, after a longjmp and
// out of a vfork child's fork.
#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <pthread.h>
#include <semaphore.h>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

static std::string told;
struct Says { std::string name; explicit Says(const char *n) : name(n) {} ~Says() { told += " ~" + name; } };
static void show(const char *what) { printf("%s:%s\n", what, told.c_str()); fflush(stdout); told.clear(); }
static int wait_for(pid_t pid) {
  int status = -1;
  return waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
static void *run(void *(*f)(void *), void *arg = nullptr) {
  pthread_t t;
  void *r = nullptr;
  pthread_create(&t, nullptr, f, arg);
  pthread_join(t, &r);
  return r;
}

static std::mutex lock;
static void *forks_inside(void *) {
  Says outer("outer");
  try {
    std::lock_guard<std::mutex> l(lock);
    Says inner("inner");
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
      atexit([] { show("  the child's only thread ends it"); });
      pthread_exit(nullptr);
    }
    told += " child " + std::to_string(wait_for(pid));
    pthread_exit(reinterpret_cast<void *>(4));
  } catch (const std::exception &) { told += " exception?"; }
  return nullptr;
}

static void *child_works(void *) {
  Says s("thread");
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) {
    told.clear();
    run([](void *) -> void * { Says t("of the child"); try { throw 1; } catch (int) { told += " caught"; } pthread_exit(nullptr); });
    show("  a thread the child made");
    _exit(3);
  }
  told += " child " + std::to_string(wait_for(pid));
  return nullptr;
}

static void *jumps(void *) {
  Says s("before");
  jmp_buf place;
  volatile int turns = 0;
  setjmp(place);
  if (turns++ < 3) longjmp(place, 1);
  Says t("after");
  pthread_exit(nullptr);
}

static sem_t ready;
static void *sleeps(void *) {
  Says s("sleeper");
  try { Says t("in try"); sem_post(&ready); for (;;) usleep(1000); }
  catch (...) { told += " all"; throw; }
}

static void *vforks(void *) {
  Says s("vforker");
  pid_t pid = vfork();
  if (pid == 0) {
    pid_t grand = fork();
    if (grand == 0) {
      told.clear();
      try { Says g("grandchild"); throw std::runtime_error("thrown"); } catch (const std::exception &e) { told += std::string(" ") + e.what(); }
      show("  a grandchild");
      _exit(5);
    }
    _exit(wait_for(grand) + 1);
  }
  told += " child " + std::to_string(wait_for(pid));
  pthread_exit(nullptr);
}

int main() {
  long r = reinterpret_cast<long>(run(forks_inside));
  show("the parent's thread");
  printf("value %ld, the lock is free: %d\n", r, lock.try_lock());
  lock.unlock();
  run(child_works);
  show("the parent's thread");
  run(jumps);
  show("after longjmp");
  sem_init(&ready, 0, 0);
  pthread_t t;
  void *v = nullptr;
  pthread_create(&t, nullptr, sleeps, nullptr);
  sem_wait(&ready);
  pthread_cancel(t);
  pthread_join(t, &v);
  told += v == PTHREAD_CANCELED ? " cancelled" : " returned";
  show("in a try");
  fflush(stdout);
  run(vforks);
  show("the parent's thread");
  int good = 0;
  for (int i = 0; i < 30; i++) { good += run(forks_inside) == reinterpret_cast<void *>(4) && told == " child 0 ~inner ~outer"; told.clear(); }
  printf("again and again: %d\n", good);
  return 0;
}
