// build: forkpic
// lib: thrower
// Exceptions thrown and caught across a library that dlopen loads, in a program that forks.
// covers: f:dlerror f:fork
#include <cstdio>
#include <stdexcept>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

#ifdef LIB_thrower
struct Dropped { ~Dropped() { puts("the library's destructor"); } };
extern "C" void thrower(int n) {
  Dropped dropped;
  if (n) throw std::runtime_error("from the library");
}
extern "C" void catcher(void (*throws)()) {
  try { throws(); } catch (int v) { printf("library caught %d\n", v); }
  fflush(stdout);
  if (fork() == 0) {
    try { throw 3; } catch (int v) { printf("child in the library %d\n", v); }
    fflush(stdout);
    _exit(0);
  }
  wait(nullptr);
}
#else
#include <dlfcn.h>
static void up() { throw 7; }
int main() {
  void *library = dlopen("./thrower.so", RTLD_NOW);
  if (!library) { puts(dlerror()); return 1; }
  auto thrower = reinterpret_cast<void (*)(int)>(dlsym(library, "thrower"));
  auto catcher = reinterpret_cast<void (*)(void (*)())>(dlsym(library, "catcher"));
  try { thrower(1); } catch (const std::exception &e) { printf("main caught %s\n", e.what()); }
  catcher(up);
  std::thread other([&] { try { thrower(1); } catch (const std::runtime_error &) { puts("thread caught"); } });
  other.join();
  fflush(stdout);
  if (fork() == 0) {
    try { thrower(1); } catch (const std::runtime_error &) { puts("child caught"); }
    fflush(stdout);
    _exit(0);
  }
  wait(nullptr);
  puts("end");
}
#endif
