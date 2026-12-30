// C++ types across shared libraries: dynamic_cast, typeid, std::any and std::function where each module has its own copy of
// a type's description, as inline classes and templates give it, with libraries loaded RTLD_LOCAL and RTLD_GLOBAL.
// build: pic
// lib: one two three four
// covers: f:dlerror
#include <any>
#include <cstdio>
#include <dlfcn.h>
#include <functional>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <map>

struct Left { virtual ~Left() {} int l = 1; };
struct Right { virtual ~Right() {} int r = 2; };
struct Both : Left, Right { int b = 3; };
struct Deep : Both { int d = 4; };
struct Virtual1 : virtual Left {};
struct Virtual2 : virtual Left {};
struct Diamond : Virtual1, Virtual2, Right {};
template <class T> struct Box : Left { T value{}; };
struct Twice { int operator()(int x) const { return 2 * x; } };
namespace { struct Hidden : Left, Right {}; }

// What every module, the program too, can make and ask. The same code each time, so each has its own copies.
struct Module {
  Left *(*make)(int what);
  void (*cast)(Left *, int *out);
  const std::type_info *(*type)(int what);
  std::any *(*any)(int what);
  std::function<int(int)> *(*function)(void);
};

static Left *make(int what) {
  switch (what) {
  case 0: return new Both;
  case 1: return new Deep;
  case 2: return new Box<int>;
  case 3: return new Box<std::string>;
  case 4: return new Diamond;
  default: return new Hidden;
  }
}
static void cast(Left *p, int *out) {
  Right *right = dynamic_cast<Right *>(p);
  out[0] = right ? right->r : 0;
  out[1] = dynamic_cast<Both *>(p) != nullptr;
  out[2] = dynamic_cast<Deep *>(p) != nullptr;
  out[3] = dynamic_cast<Box<int> *>(p) != nullptr;
  out[4] = dynamic_cast<Box<std::string> *>(p) != nullptr;
  out[5] = dynamic_cast<Diamond *>(p) != nullptr;
  out[6] = dynamic_cast<Hidden *>(p) != nullptr;
  Both *both = dynamic_cast<Both *>(right);
  out[7] = both ? both->b : 0;
  out[8] = right && dynamic_cast<Left *>(right) == p;
  out[9] = dynamic_cast<void *>(p) != nullptr;
}
static const std::type_info *type(int what) {
  switch (what) {
  case 0: return &typeid(Both);
  case 1: return &typeid(Deep);
  case 2: return &typeid(Box<int>);
  case 3: return &typeid(Box<std::string>);
  case 4: return &typeid(Diamond);
  default: return &typeid(Hidden);
  }
}
static std::any *any(int what) {
  if (what == 0) return new std::any(Box<int>());
  if (what == 1) return new std::any(std::string("text"));
  return new std::any(Twice());
}
static std::function<int(int)> *function(void) { return new std::function<int(int)>(Twice()); }

#if defined(LIB_one) || defined(LIB_two) || defined(LIB_three) || defined(LIB_four)

extern "C" Module module_table = { make, cast, type, any, function };

#else

static const char *whats[] = { "both", "deep", "box-int", "box-string", "diamond", "hidden" };

static void pair(const char *from, const Module &maker, const char *to, const Module &asker) {
  for (int what = 0; what < 6; what++) {
    Left *object = maker.make(what);
    int out[10];
    asker.cast(object, out);
    printf("%s>%s %s: cast", from, to, whats[what]);
    for (int i = 0; i < 10; i++) printf(" %d", out[i]);
    const std::type_info &made = typeid(*object), &asked = *asker.type(what);
    printf("; typeid %d %d %d", made == asked, made.hash_code() == asked.hash_code(), std::type_index(made) == std::type_index(asked));
    std::map<std::type_index, int> ordered{ { std::type_index(made), 1 } };
    std::unordered_map<std::type_index, int> hashed{ { std::type_index(made), 1 } };
    printf(" found %zu %zu\n", ordered.count(std::type_index(asked)), hashed.count(std::type_index(asked)));
    delete object;
  }
  std::any *box = maker.any(0), *text = maker.any(1), *twice = maker.any(2);
  printf("%s>%s any: %d %d %d %d\n", from, to, std::any_cast<Box<int>>(box) != nullptr, std::any_cast<std::string>(text) != nullptr,
         std::any_cast<Twice>(twice) != nullptr, std::any_cast<int>(box) != nullptr);
  std::function<int(int)> *f = maker.function();
  printf("%s>%s function: %d %d %d\n", from, to, (*f)(21), f->target<Twice>() != nullptr, f->target<int (*)(int)>() != nullptr);
}

int main() {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  static const Module here = { make, cast, type, any, function };
#ifdef ALONE
  pair("program", here, "program", here);
#else
  const char *files[] = { "./one.so", "./two.so", "./three.so", "./four.so" };
  const Module *module[4];
  for (int i = 0; i < 4; i++) {
    void *handle = dlopen(files[i], RTLD_NOW | (i < 2 ? RTLD_LOCAL : RTLD_GLOBAL));
    if (!handle) { printf("dlopen: %s\n", dlerror()); return 1; }
    module[i] = static_cast<const Module *>(dlsym(handle, "module_table"));
  }
  pair("program", here, "program", here);
  pair("program", here, "local", *module[0]);
  pair("local", *module[0], "program", here);
  pair("local", *module[0], "local2", *module[1]);
  pair("program", here, "global", *module[2]);
  pair("global", *module[2], "program", here);
  pair("global", *module[2], "global2", *module[3]);
  pair("local", *module[0], "global", *module[2]);
#endif
  return 0;
}
#endif
