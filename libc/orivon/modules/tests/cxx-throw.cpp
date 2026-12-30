// Exceptions of a type a library throws, caught where the type's description is another copy: in the program, in another
// library, and the other way round; libraries loaded RTLD_LOCAL and RTLD_GLOBAL.
// build: pic
// lib: one two three four
// covers: f:dlerror
#include <cstdio>
#include <dlfcn.h>
#include <exception>
#include <stdexcept>
#include <string>
#include <typeinfo>

struct Base { virtual ~Base() {} virtual const char *who() const { return "base"; } };
struct Other { virtual ~Other() {} int n = 5; };
struct Error : Base, Other { const char *who() const override { return "error"; } };
template <class T> struct Holding : Base { T value{}; const char *who() const override { return "holding"; } };
struct Plain { int n = 9; };
struct Trouble : std::runtime_error { Trouble() : std::runtime_error("trouble") {} };
namespace { struct Hidden : Base {}; }

typedef void (*Thrower)(int);
struct Module { Thrower raise; int (*catching)(Thrower, int); };

static void raise_one(int what) {
  switch (what) {
  case 0: throw Error();
  case 1: throw Holding<int>();
  case 2: throw Plain();
  case 3: throw Trouble();
  case 4: { static Error e; throw static_cast<Base *>(&e); }
  case 5: throw std::out_of_range("range");
  default: throw Hidden();
  }
}
// Which handler took it, the most derived first.
static int catching(Thrower thrower, int what) {
  try {
    try { thrower(what); }
    catch (Error &) { return 1; }
    catch (Holding<int> &h) { return 2 + h.value * 0; }
    catch (Other &) { return 3; }
    catch (Plain &p) { return p.n; }
    catch (Trouble &) { return 4; }
    catch (std::logic_error &) { return 5; }
    catch (Hidden &) { return 6; }
    catch (Base *b) { return b->who()[0] == 'e' ? 7 : -7; }
    catch (...) {
      std::exception_ptr kept = std::current_exception();
      std::rethrow_exception(kept);
    }
  } catch (const std::exception &) { return 10; }
  catch (Base &) { return 11; }
  catch (...) { return 12; }
  return 0;
}

#if defined(LIB_one) || defined(LIB_two) || defined(LIB_three) || defined(LIB_four)

extern "C" Module module_table = { raise_one, catching };

#else

static void pair(const char *from, Thrower thrower, const char *to, int (*catcher)(Thrower, int)) {
  printf("%s>%s:", from, to);
  for (int what = 0; what < 7; what++) printf(" %d", catcher(thrower, what));
  printf("\n");
}

int main() {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  const char *files[] = { "./one.so", "./two.so", "./three.so", "./four.so" };
  const Module *module[4];
  for (int i = 0; i < 4; i++) {
    void *handle = dlopen(files[i], RTLD_NOW | (i < 2 ? RTLD_LOCAL : RTLD_GLOBAL));
    if (!handle) { printf("dlopen: %s\n", dlerror()); return 1; }
    module[i] = static_cast<const Module *>(dlsym(handle, "module_table"));
  }
  pair("program", raise_one, "program", catching);
  pair("program", raise_one, "local", module[0]->catching);
  pair("local", module[0]->raise, "program", catching);
  pair("local", module[0]->raise, "local2", module[1]->catching);
  pair("program", raise_one, "global", module[2]->catching);
  pair("global", module[2]->raise, "program", catching);
  pair("global", module[2]->raise, "global2", module[3]->catching);
  pair("local", module[0]->raise, "global", module[2]->catching);
  return 0;
}
#endif
