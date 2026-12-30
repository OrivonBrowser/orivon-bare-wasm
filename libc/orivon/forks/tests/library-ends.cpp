// build: pic
// covers: f:pthread_exit f:pthread_cancel
// lib: ends
// libflags: -lc++ -lc++abi
// A thread that ends inside a shared library, called from the program or running the library's own function, runs the destructors on both sides.
#include <cstdio>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>

struct Says { const char *name; ~Says() { printf("~%s\n", name); fflush(stdout); } };
extern "C" typedef void callback(void);

#ifdef LIB_ends
extern "C" void lib_calls(callback *f) { Says s{"library's frame"}; f(); puts("never"); }
extern "C" void lib_ends(long value) { Says s{"library's object"}; pthread_exit(reinterpret_cast<void *>(value)); }
extern "C" void *lib_thread(void *ready) { Says s{"library's thread"}; sem_post(static_cast<sem_t *>(ready)); for (;;) usleep(1000); }
#else
#include <dlfcn.h>
static void (*lib_calls)(callback *);
static void (*lib_ends)(long);
static void ends(void) { Says s{"program's callback"}; pthread_exit(reinterpret_cast<void *>(2)); }
static void *through_lib(void *) { Says s{"program's thread"}; lib_calls(ends); return nullptr; }
static void *in_lib(void *) { Says s{"program's thread"}; try { lib_ends(1); } catch (...) { puts("caught"); throw; } return nullptr; }

int main() {
  void *lib = dlopen("./ends.so", RTLD_NOW);
  if (lib == nullptr) { puts(dlerror()); return 1; }
  lib_calls = reinterpret_cast<void (*)(callback *)>(dlsym(lib, "lib_calls"));
  lib_ends = reinterpret_cast<void (*)(long)>(dlsym(lib, "lib_ends"));
  auto lib_thread = reinterpret_cast<void *(*)(void *)>(dlsym(lib, "lib_thread"));
  pthread_t t;
  void *r = nullptr;
  pthread_create(&t, nullptr, in_lib, nullptr);
  pthread_join(t, &r);
  printf("value %ld\n", reinterpret_cast<long>(r));
  pthread_create(&t, nullptr, through_lib, nullptr);
  pthread_join(t, &r);
  printf("value %ld\n", reinterpret_cast<long>(r));
  sem_t ready;
  sem_init(&ready, 0, 0);
  pthread_create(&t, nullptr, lib_thread, &ready);
  sem_wait(&ready);
  pthread_cancel(t);
  pthread_join(t, &r);
  printf("cancelled %d\n", r == PTHREAD_CANCELED);
  return 0;
}
#endif
