// build: eh
// covers: f:pthread_exit f:pthread_cancel b:42
// limit: 60
// A thread that ends by pthread_exit, or is cancelled, runs the destructors of the C++ objects on its stack, innermost first and among them the
// handlers of pthread_cleanup_push, before its thread_locals.
#include <cerrno>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <semaphore.h>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

static std::string told;
struct Says {
  const char *name;
  explicit Says(const char *n) : name(n) {}
  ~Says() { told += std::string(" ~") + name; }
};
static void handler(void *arg) { told += std::string(" ") + static_cast<const char *>(arg); }
static void show(const char *what) { printf("%s:%s\n", what, told.c_str()); fflush(stdout); told.clear(); }
static void *run(void *(*f)(void *), void *arg = nullptr) {
  pthread_t t;
  void *r = nullptr;
  if (pthread_create(&t, nullptr, f, arg) != 0) return nullptr;
  pthread_join(t, &r);
  return r;
}

__attribute__((noinline)) static void deeper(int n) {
  Says s(n == 0 ? "bottom" : "level");
  if (n == 0) pthread_exit(reinterpret_cast<void *>(42));
  deeper(n - 1);
  told += " never";
}
static void *exits(void *) { Says a("a"); { Says gone("gone"); } deeper(2); return nullptr; }

static std::mutex lock;
static void *holds(void *) { std::lock_guard<std::mutex> l(lock); pthread_exit(nullptr); }

static void *ordered(void *) {
  Says one("one");
  pthread_cleanup_push(handler, const_cast<char *>("first"));
  Says two("two");
  pthread_cleanup_push(handler, const_cast<char *>("second"));
  Says three("three");
  pthread_exit(nullptr);
  pthread_cleanup_pop(0);
  pthread_cleanup_pop(0);
  return nullptr;
}
static void scopes() {
  pthread_cleanup_push(handler, const_cast<char *>("popped"));
  pthread_cleanup_pop(1);
  pthread_cleanup_push(handler, const_cast<char *>("not"));
  pthread_cleanup_pop(0);
  try {
    pthread_cleanup_push(handler, const_cast<char *>("thrown"));
    throw 1;
    pthread_cleanup_pop(0);
  } catch (int) { told += " caught"; }
}

struct Local { ~Local() { told += " thread_local"; } };
static void *last(void *) {
  static thread_local Local l;
  (void)&l;
  Says s("stack");
  pthread_exit(nullptr);
}

static void *through_catches(void *) {
  Says s("outer");
  try {
    try { Says i("inner"); pthread_exit(reinterpret_cast<void *>(7)); }
    catch (const std::exception &) { told += " exception?"; }
    catch (int) { told += " int?"; }
  } catch (...) {
    told += " all";
    try { throw std::runtime_error("x"); } catch (const std::exception &e) { told += std::string(" ") + e.what(); }
    throw;
  }
  return nullptr;
}

static sem_t ready;
static std::condition_variable cv;
static bool never;
static void *in_usleep(void *) { Says s("sleeper"); sem_post(&ready); for (;;) usleep(1000); }
static void *in_read(void *arg) { Says s("reader"); std::vector<int> v(100); char c; sem_post(&ready); while (read(*static_cast<int *>(arg), &c, 1) < 0) {} return nullptr; }
static void *in_cv(void *) {
  Says s("waiter");
  std::unique_lock<std::mutex> l(lock);
  sem_post(&ready);
  cv.wait(l, [] { return never; });
  return nullptr;
}
static void *in_cv_for(void *) {
  Says s("timed");
  std::unique_lock<std::mutex> l(lock);
  sem_post(&ready);
  cv.wait_for(l, std::chrono::hours(1), [] { return never; });
  return nullptr;
}
static void *in_stream(void *arg) {
  Says s("streamer");
  std::ifstream f(static_cast<const char *>(arg));
  std::string line;
  sem_post(&ready);
  std::getline(f, line);
  told += " went on";
  return nullptr;
}
static FILE *shared_stream;
static void *in_fgets(void *) {
  Says s("stdio");
  std::lock_guard<std::mutex> l(lock);
  char text[20];
  sem_post(&ready);
  fgets(text, sizeof text, shared_stream);
  told += " went on";
  return nullptr;
}
static void *in_testcancel(void *) { Says s("tester"); sem_post(&ready); for (;;) { pthread_testcancel(); sched_yield(); } }
static void *in_try(void *) {
  Says s("tries");
  try { Says i("within"); sem_post(&ready); for (;;) pause(); }
  catch (const std::exception &) { told += " exception?"; }
  return nullptr;
}
static void *masked(void *) {
  Says s("masked");
  int was;
  pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &was);
  sem_post(&ready);
  usleep(20000);
  told += " worked";
  pthread_setcancelstate(was, nullptr);
  usleep(1);
  told += " never";
  return nullptr;
}
static void cancel(const char *what, void *(*f)(void *), void *arg = nullptr) {
  pthread_t t;
  void *r = nullptr;
  pthread_create(&t, nullptr, f, arg);
  sem_wait(&ready);
  usleep(5000);
  pthread_cancel(t);
  pthread_join(t, &r);
  told += r == PTHREAD_CANCELED ? " canceled" : " returned";
  show(what);
}

static void on_signal(int) { Says s("handler"); pthread_exit(reinterpret_cast<void *>(3)); }
static void *raises(void *) { Says s("raiser"); sem_post(&ready); for (;;) pause(); }

static int compare(const void *, const void *) { Says s("compare"); pthread_exit(nullptr); }
static void *in_qsort(void *) { Says s("sorter"); int v[] = {3, 1, 2}; qsort(v, 3, sizeof v[0], compare); return nullptr; }

static void child(const char *what, const char *self, const char *name) {
  fflush(stdout);
  std::string line = "exec " + std::string(self) + " " + name + " 2>&1";
  FILE *p = popen(line.c_str(), "r");
  char text[300];
  printf("%s:\n", what);
  while (p != nullptr && fgets(text, sizeof text, p) != nullptr) printf("  %s", text);
  int status = pclose(p);
  if (WIFEXITED(status)) printf("  exit %d\n", WEXITSTATUS(status));
  else printf("  signal %d\n", WTERMSIG(status));
}

int main(int argc, char **argv) {
  if (argc > 1) {
    std::string which = argv[1];
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (which == "main") {
      struct Prints { ~Prints() { puts("main's object"); } };
      atexit([] { puts("atexit"); });
      static Prints *kept = new Prints;
      (void)kept;
      std::thread([] { usleep(20000); puts("the other thread went on"); }).detach();
      Prints p;
      pthread_exit(nullptr);
    }
    if (which == "alone") { struct Prints { ~Prints() { puts("main's object"); } } p; pthread_exit(nullptr); }
    return 5;
  }
  char self[4096] = "";
  if (readlink("/proc/self/exe", self, sizeof self - 1) < 0) return 1;
  sem_init(&ready, 0, 0);

  long r = reinterpret_cast<long>(run(exits));
  show("pthread_exit");
  printf("its value: %ld\n", r);
  for (int i = 0; i < 50; i++) run(holds);
  printf("the lock is free: %d\n", lock.try_lock()); lock.unlock();
  run(ordered);
  show("handlers and destructors");
  scopes();
  show("handlers without an end");
  run(last);
  show("what comes after");
  r = reinterpret_cast<long>(run(through_catches));
  show("through a try");
  printf("its value: %ld\n", r);
  std::thread([] { Says s("in a std::thread"); pthread_exit(nullptr); }).join();
  show("std::thread");
  run([](void *) -> void * { auto p = std::make_unique<Says>("owned"); std::ofstream f("written"); f << "flushed"; pthread_exit(nullptr); });
  std::string text;
  std::getline(std::ifstream("written"), text);
  told += " " + text;
  show("a file and a unique_ptr");
  unlink("written");

  cancel("cancelled in usleep", in_usleep);
  int p[2];
  if (pipe(p) != 0) return 1;
  cancel("in read", in_read, &p[0]);
  mkfifo("fifo", 0600);
  int both = open("fifo", O_RDWR);
  char name[] = "fifo";
  cancel("in getline of an ifstream", in_stream, name);
  shared_stream = fdopen(open("fifo", O_RDONLY), "r");
  cancel("in fgets", in_fgets);
  printf("the lock is free: %d\n", lock.try_lock()); lock.unlock();
  if (write(both, "next\n", 5) == 5) run([](void *) -> void * { char text[20] = ""; fgets(text, sizeof text, shared_stream); told += std::string(" ") + strtok(text, "\n"); return nullptr; });
  show("the stream is free for another");
  fclose(shared_stream);
  close(both);
  unlink("fifo");
  cancel("in condition_variable::wait", in_cv);
  printf("the lock is free: %d\n", lock.try_lock()); lock.unlock();
  cancel("in wait_for", in_cv_for);
  printf("the lock is free: %d\n", lock.try_lock()); lock.unlock();
  cancel("in pthread_testcancel", in_testcancel);
  cancel("in a try", in_try);
  cancel("while disabled", masked);

  signal(SIGUSR1, on_signal);
  pthread_t t;
  void *got = nullptr;
  pthread_create(&t, nullptr, raises, nullptr);
  sem_wait(&ready);
  usleep(5000);
  pthread_kill(t, SIGUSR1);
  pthread_join(t, &got);
  r = reinterpret_cast<long>(got);
  show("pthread_exit in a signal handler");
  printf("its value: %ld\n", r);
  run(in_qsort);
  show("in a function qsort calls");

  std::vector<std::thread> all;
  static std::mutex counting;
  static int ended;
  struct Counts { ~Counts() { std::lock_guard<std::mutex> l(counting); ended++; } };
  for (int i = 0; i < 20; i++) all.emplace_back([] { Counts a, b; std::vector<Counts> c(3); pthread_exit(nullptr); });
  for (auto &t : all) t.join();
  printf("twenty at once: %d\n", ended);

  child("pthread_exit in main", self, "main");
  child("alone", self, "alone");
  return 0;
}
