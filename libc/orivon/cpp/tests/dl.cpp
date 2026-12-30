// build: pic
// flags: -std=c++20
// lib: plug
// limit: 240
// covers:
#include <cstdio>
#include <dlfcn.h>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <typeinfo>
#include <vector>
#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
struct Shape { virtual ~Shape() {} virtual std::string name() const = 0; };
struct Square : Shape { std::string name() const override { return "square"; } };
struct PlugError : std::runtime_error { int n; PlugError(int n) : std::runtime_error("plug error"), n(n) {} };
#ifdef LIB_plug
struct Noisy { const char *n; Noisy(const char *n) : n(n) { SAY("made %s", n); } ~Noisy() { SAY("gone %s", n); } };
static Noisy g("lib static");
struct Circle : Shape { std::string name() const override { return "circle"; } };
extern "C" Shape *make() { return new Circle; }
extern "C" void thrower(int n) { throw PlugError(n); }
extern "C" bool is_square(Shape *s) { return dynamic_cast<Square *>(s) != nullptr; }
extern "C" const std::type_info *type_of_square() { return &typeid(Square); }
extern "C" void call_back(void (*f)()) { try { f(); } catch (PlugError &e) { SAY("lib caught %d", e.n); throw; } }
extern "C" void say(const char *s) { std::cout << "lib cout " << s << std::endl; }
extern "C" void touch_tls() { thread_local Noisy t("lib thread_local"); }
extern "C" int lazy() { static Noisy s("lib local static"); return 4; }
extern "C" std::string *mkstr() { return new std::string(100, 'z'); }
extern "C" std::exception_ptr *mkep() { try { throw PlugError(77); } catch (...) { return new std::exception_ptr(std::current_exception()); } }
#else
static void from_main() { throw PlugError(9); }
int main() {
  void *h = dlopen("./plug.so", RTLD_NOW | RTLD_LOCAL);
  if (!h) { SAY("dlopen: %s", dlerror()); return 1; }
  auto make = (Shape * (*)()) dlsym(h, "make");
  std::unique_ptr<Shape> c(make()); SAY("%s square %d", c->name().c_str(), dynamic_cast<Square *>(c.get()) != nullptr);
  Square sq; SAY("is_square %d %d", ((bool (*)(Shape *))dlsym(h, "is_square"))(&sq), ((bool (*)(Shape *))dlsym(h, "is_square"))(c.get()));
  auto t = ((const std::type_info *(*)())dlsym(h, "type_of_square"))(); SAY("same type %d hash %d", *t == typeid(Square), t->hash_code() == typeid(Square).hash_code());
  auto thrower = (void (*)(int))dlsym(h, "thrower");
  try { thrower(3); } catch (PlugError &e) { SAY("caught %s %d", e.what(), e.n); }
  try { thrower(4); } catch (std::exception &e) { SAY("as exception %s", e.what()); }
  try { ((void (*)(void (*)()))dlsym(h, "call_back"))(from_main); } catch (PlugError &e) { SAY("main caught again %d", e.n); }
  auto say = (void (*)(const char *))dlsym(h, "say"); std::cout << "main first " ; say("one"); std::cout << "main after" << std::endl;
  std::unique_ptr<std::string> s(((std::string * (*)()) dlsym(h, "mkstr"))()); s->append(100, 'q'); SAY("str %zu", s->size());
  std::unique_ptr<std::exception_ptr> ep(((std::exception_ptr * (*)()) dlsym(h, "mkep"))()); try { std::rethrow_exception(*ep); } catch (PlugError &e) { SAY("ep %d", e.n); }
  auto touch = (void (*)())dlsym(h, "touch_tls"); std::thread([&] { touch(); SAY("body"); }).join(); SAY("joined");
  auto lazy = (int (*)())dlsym(h, "lazy"); SAY("%d %d", lazy(), lazy());
  std::thread([&] { try { thrower(8); } catch (PlugError &e) { SAY("thread caught %d", e.n); } }).join();
  SAY("end");
}
#endif
