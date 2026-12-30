// C++ across the program and libraries it opens, each built with its own copy of the C++ library: streams, locales and facets,
// std::call_once, variables of inline functions and templates, inline variables, thread_local with destructors, exceptions and
// dynamic_cast both ways, std::shared_ptr and std::function made here and dropped there, operator new replaced by the program,
// statics destroyed when a library is closed.
// build: pic
// flags: -std=c++17 -Wl,-E
// lib: one two life
// covers: f:dlopen f:dlsym f:dlclose
#include <dlfcn.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <functional>
#include <iomanip>
#include <iostream>
#include <locale>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

struct Shape { virtual ~Shape() {} virtual std::string name() const { return "shape"; } };
struct Round : Shape { std::string name() const override { return "round"; } int r = 4; };
struct Other { virtual ~Other() {} };
struct Problem : std::runtime_error { int code; Problem(int c) : std::runtime_error("problem " + std::to_string(c)), code(c) {} };
inline int &counter() { static int n = 100; return n; }
inline std::string &text() { static std::string s = "made once"; return s; }
template <class T> struct Registry { static std::vector<std::string> names; static std::map<std::string, int> &all() { static std::map<std::string, int> m; return m; } };
template <class T> std::vector<std::string> Registry<T>::names;
inline int inline_variable = 7;
inline std::once_flag flag;
inline int once_runs = 0;
inline void once() { std::call_once(flag, [] { once_runs++; }); }
struct Upper : std::numpunct<char> { char do_decimal_point() const override { return ';'; } std::string do_grouping() const override { return "\3"; } char do_thousands_sep() const override { return '_'; } };

static std::string stream_all() {
  std::ostringstream o; o << 42 << ' ' << 2.5 << ' ' << std::hex << 255 << ' ' << std::setw(6) << std::setfill('*') << "ab" << ' ' << std::boolalpha << true;
  std::istringstream in("12 3.5 word"); int i; double d; std::string w; in >> i >> d >> w;
  o << ' ' << std::dec << i + 1 << ' ' << d << ' ' << w << ' ' << o.good() << in.eof();
  std::ostringstream l; l.imbue(std::locale(std::locale::classic(), new Upper)); l << 1234567 << ' ' << 1.5; o << ' ' << l.str();
  return o.str();
}

struct Table {
  std::string (*streams)();
  void (*print)(const char *);
  int (*count)();
  std::string *(*where)();
  void (*add)(const char *);
  int *(*variable)();
  void (*once)();
  void (*throws)(int);
  int (*catches)(void (*)(int), int);
  int (*casts)(Shape *);
  Shape *(*make)();
  std::shared_ptr<std::string> (*shared)();
  std::function<std::string(int)> (*function)(int);
  void (*nested)();
  bool (*match)(const std::string &);
  void *(*news)(size_t);
};
static Table table = {
  stream_all, [](const char *who) { std::cout << who << " says " << 1.25 << std::endl; }, [] { return ++counter(); }, [] { return &text(); },
  [](const char *n) { Registry<int>::names.push_back(n); Registry<int>::all()[n]++; }, [] { return &inline_variable; }, once,
  [](int c) { if (c < 0) throw c; if (c == 0) throw std::string("text"); throw Problem(c); },
  [](void (*f)(int), int c) { try { f(c); } catch (const Problem &p) { return p.code; } catch (const std::string &s) { return (int)s.size(); } catch (int i) { return -i * 10; } return 0; },
  [](Shape *s) { return (dynamic_cast<Round *>(s) != nullptr) + 2 * (dynamic_cast<Other *>(s) != nullptr); },
  []() -> Shape * { return new Round; }, [] { return std::make_shared<std::string>("shared"); },
  [](int a) -> std::function<std::string(int)> { std::string big(100, 'x'); return [a, big](int b) { return std::to_string(a + b) + big.substr(0, 2); }; },
  [] { try { try { throw Problem(1); } catch (...) { std::throw_with_nested(std::logic_error("outer")); } } catch (const std::exception &e) { try { std::rethrow_if_nested(e); } catch (const Problem &p) { std::cout << e.what() << '<' << p.what() << std::endl; } } },
  [](const std::string &s) { return std::regex_match(s, std::regex("[a-z]+[0-9]{2,}")); }, [](size_t n) { return ::operator new(n); },
};

#if defined(LIB_one) || defined(LIB_two)
extern "C" __attribute__((visibility("default"))) Table *get() { return &table; }
#elif defined(LIB_life)
struct Loud { const char *n; Loud(const char *n) : n(n) { printf("[%s up]", n); } ~Loud() { printf("[%s gone]", n); } };
static Loud global("global");
extern "C" void use() { static Loud local("local"); std::ostringstream o; o << 3.5; printf(" %s %d ", o.str().c_str(), o.good()); fflush(stdout); }
#else
static std::atomic<int> news;
void *operator new(size_t n) { news++; void *p = malloc(n ? n : 1); if (!p) throw std::bad_alloc(); return p; }
void operator delete(void *p) noexcept { free(p); }
void operator delete(void *p, size_t) noexcept { free(p); }

static void pair(const char *what, Table &a, Table &b) {
  printf("%s: streams %d", what, a.streams() == b.streams());
  std::unique_ptr<Shape> s(a.make()); printf(" cast %d name %s", b.casts(s.get()), s->name().c_str());
  printf(" catch %d %d %d", b.catches(a.throws, 5), b.catches(a.throws, 0), b.catches(a.throws, -3));
  std::shared_ptr<std::string> p = a.shared(); std::weak_ptr<std::string> w = p; p.reset(); printf(" shared %d", w.expired());
  printf(" function %s", b.function(2)(a.function(1)(3).size()).c_str());
  printf(" match %d%d\n", a.match("abc123"), b.match("abc1"));
}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  std::cout << "first " << 1 << ' ' << 2.5 << std::endl;
  std::ostringstream mine; mine << 1 << 2.5;
  Table *t[2]; void *h[2]; const char *files[] = { "./one.so", "./two.so" };
  for (int i = 0; i < 2; i++) { h[i] = dlopen(files[i], RTLD_NOW | (i ? RTLD_GLOBAL : RTLD_LOCAL)); if (!h[i]) { puts(dlerror()); return 1; } t[i] = ((Table * (*)())dlsym(h[i], "get"))(); }
  puts(stream_all().c_str());
  for (int round = 0; round < 3; round++) for (int i = 0; i < 2; i++) puts(t[i]->streams().c_str());
  for (int i = 0; i < 2; i++) { t[i]->print(files[i]); t[i]->nested(); }
  mine << 7; printf("mine %s %d\n", mine.str().c_str(), mine.good());
  printf("one counter: %d", table.count()); printf(" %d", t[0]->count()); printf(" %d\n", t[1]->count());
  printf("one text: %d %d %s\n", t[0]->where() == &text(), t[1]->where() == &text(), text().c_str());
  t[0]->add("a"); t[1]->add("b"); table.add("a"); printf("one registry: %zu %zu %d\n", Registry<int>::names.size(), Registry<int>::all().size(), Registry<int>::all()["a"]);
  printf("one variable: %d %d\n", t[0]->variable() == &inline_variable, t[1]->variable() == &inline_variable);
  t[0]->once(); t[1]->once(); once(); printf("once: %d\n", once_runs);
  pair("one two", *t[0], *t[1]); pair("two one", *t[1], *t[0]); pair("one program", *t[0], table); pair("program two", table, *t[1]);
  int before = news; void *made = t[0]->news(10); printf("the program's new: %d\n", news - before); ::operator delete(made);
  std::string other; int caught = 0;
  std::thread th([&] { other = t[0]->streams(); caught = t[1]->catches(t[0]->throws, 9); std::cout << "in a thread" << std::endl; }); th.join();
  printf("thread %d %d\n", other == t[1]->streams(), caught);
  for (int i = 0; i < 3; i++) { void *l = dlopen("./life.so", RTLD_NOW); auto use = (void (*)())dlsym(l, "use"); use(); use(); printf("close %d\n", dlclose(l)); }
  std::cout << "last " << 3.75 << std::endl;
  return 0;
}
#endif
