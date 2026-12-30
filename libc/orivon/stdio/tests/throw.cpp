// A C++ exception thrown in one library, through another, caught in the program.
// build: pic
// lib: thrower middle
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>
#ifdef LIB_thrower
struct Guard { ~Guard() { puts("guard in thrower"); } };
extern "C" void fire(int k) { Guard g; if (k == 1) throw std::runtime_error("from thrower"); if (k == 2) throw 7; if (k == 3) throw std::string("str"); puts("no throw"); }
#elif defined LIB_middle
struct Guard { ~Guard() { puts("guard in middle"); } };
extern "C" void through(void (*f)(int), int k) { Guard g; f(k); }
extern "C" int caught_in_middle(void (*f)(int)) { try { f(1); } catch (const std::exception &e) { printf("middle caught %s\n", e.what()); return 1; } return 0; }
#else
int main() {
  setvbuf(stdout, NULL, _IONBF, 0);
  void *t = dlopen("./thrower.so", RTLD_NOW), *m = dlopen("./middle.so", RTLD_NOW);
  auto fire = (void (*)(int))dlsym(t, "fire"); auto through = (void (*)(void (*)(int), int))dlsym(m, "through"); auto in = (int (*)(void (*)(int)))dlsym(m, "caught_in_middle");
  for (int k = 0; k < 4; k++) { try { through(fire, k); } catch (const std::runtime_error &e) { printf("runtime %s\n", e.what()); } catch (int v) { printf("int %d\n", v); } catch (const std::string &s) { printf("string %s\n", s.c_str()); } }
  printf("%d\n", in(fire));
  std::thread th([&] { try { through(fire, 1); } catch (const std::exception &e) { printf("thread caught %s\n", e.what()); } }); th.join();
}
#endif
