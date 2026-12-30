// A C program that opens C++ libraries, each with a C++ library of its own: streams, exceptions inside and between them, a
// thread that threw in a library that is closed before the thread ends, many times over.
// build: pic
// lib: alone other
// flags: -std=c++17
// libflags: -lc++ -lc++abi -lunwind
// limit: 90
// covers: f:dlopen f:dlsym f:dlclose
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#if defined(LIB_alone) || defined(LIB_other)
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <vector>
extern "C" int use(int n) {
  std::ostringstream o; o << std::setprecision(3) << n << ' ' << 1.0 / 3 << ' ' << std::string("text");
  try { if (n % 2) throw std::runtime_error("odd"); std::vector<int> v; v.at(3); }
  catch (const std::out_of_range &) { o << " range"; } catch (const std::exception &e) { o << ' ' << e.what(); }
  std::cout << o.str() << std::endl;
  return o.good();
}
extern "C" int quiet(int n) { try { throw n; } catch (int i) { std::ostringstream o; o << i; return o.str() == std::to_string(n); } }
extern "C" void thrower(int n) { throw std::out_of_range("of the other"); }
extern "C" int catcher(void (*f)(int)) { try { f(1); } catch (const std::logic_error &e) { return !strcmp(e.what(), "of the other"); } return -1; }
#else
extern "C" {
static pthread_barrier_t gate;
static void *thread(void *f) { long ok = ((int (*)(int))f)(77); pthread_barrier_wait(&gate); pthread_barrier_wait(&gate); return (void *)ok; }
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  void *a = dlopen("./alone.so", RTLD_NOW), *b = dlopen("./other.so", RTLD_NOW);
  if (!a || !b) { puts(dlerror()); return 1; }
  for (int i = 0; i < 4; i++) { int g = ((int (*)(int))dlsym(i % 2 ? a : b, "use"))(i); printf("good %d\n", g); }
  printf("between: %d\n", ((int (*)(void (*)(int)))dlsym(a, "catcher"))((void (*)(int))dlsym(b, "thrower")));
  printf("closed: %d", dlclose(a)); printf(" %d\n", dlclose(b));
  pthread_barrier_init(&gate, NULL, 2);
  long bad = 0;
  for (int i = 0; i < 60; i++) {
    a = dlopen("./alone.so", RTLD_NOW); if (!a) { puts(dlerror()); break; }
    int (*quiet)(int) = (int (*)(int))dlsym(a, "quiet"); void *r;
    pthread_t t; pthread_create(&t, NULL, thread, (void *)quiet); pthread_barrier_wait(&gate);
    bad += !quiet(i); bad += dlclose(a) != 0; pthread_barrier_wait(&gate); pthread_join(t, &r); bad += r != (void *)1;
  }
  printf("bad %ld\n", bad);
  return 0;
}
}
#endif
