// build: fork
// What is thrown and what catches it, in a program that can fork.
#include <cstdio>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <vector>

struct Base { virtual ~Base() {} virtual const char *what() const { return "base"; } };
struct Other { int tag = 7; };
struct Derived : Other, Base { const char *what() const override { return "derived"; } };
struct Noisy { const char *name; ~Noisy() { printf(" drop %s\n", name); } };

static void deep(int depth) {
  Noisy one{depth == 0 ? "bottom" : "frame"};
  if (depth == 0) throw std::out_of_range("index 9");
  deep(depth - 1);
}

static int wide(long long a, double b, float c, int d) {
  if (d) throw d;
  return static_cast<int>(a + b + c);
}

int main() {
  try { deep(3); } catch (const std::logic_error &e) { printf("logic %s\n", e.what()); }
  try { throw Derived(); } catch (const Base &b) { printf("by base %s\n", b.what()); }
  try { static Derived d; throw &d; } catch (Base *b) { printf("pointer %s\n", b->what()); }
  try { throw std::string("text"); } catch (int) { puts("no"); } catch (const std::string &s) { printf("string %s\n", s.c_str()); }
  try { throw 3.5; } catch (int) { puts("no"); } catch (...) { puts("catch all"); }
  try { try { throw 4; } catch (int v) { throw v + 1; } } catch (int v) { printf("thrown again %d\n", v); }
  try { try { throw std::runtime_error("kept"); } catch (...) { throw; } } catch (const std::exception &e) { printf("rethrown %s, %s\n", e.what(), typeid(e) == typeid(std::runtime_error) ? "runtime_error" : "other"); }
  std::exception_ptr later;
  try { throw std::length_error("stored"); } catch (...) { later = std::current_exception(); }
  try { std::rethrow_exception(later); } catch (const std::length_error &e) { printf("from the pointer %s\n", e.what()); }
  try {
    try { throw std::runtime_error("inner"); } catch (...) { std::throw_with_nested(std::logic_error("outer")); }
  } catch (const std::exception &e) {
    printf("%s", e.what());
    try { std::rethrow_if_nested(e); } catch (const std::exception &n) { printf(" holds %s\n", n.what()); }
  }
  struct During { ~During() { printf("uncaught %d\n", std::uncaught_exceptions()); try { throw 'x'; } catch (char) { puts(" one inside a destructor"); } } };
  try { During d; throw 1; } catch (int) { printf("after %d\n", std::uncaught_exceptions()); }
  try { std::vector<int> v(3); v.at(10) = 1; } catch (const std::out_of_range &) { puts("vector at"); }
  try { std::string s = std::to_string(1); s.substr(9); } catch (const std::out_of_range &) { puts("substr"); }
  try { std::stoi("none"); } catch (const std::invalid_argument &) { puts("stoi"); }
  try { volatile size_t much = 0xf0000000u; char *p = new char[much]; p[0] = 1; puts("allocated"); } catch (const std::bad_alloc &) { puts("bad_alloc"); }
  try { Base b; (void)dynamic_cast<Derived &>(static_cast<Base &>(b)); } catch (const std::bad_cast &) { puts("bad_cast"); }
  printf("wide %d\n", wide(1LL << 2, 2.5, 1.5f, 0));
  try { wide(1, 2, 3, 8); } catch (int v) { printf("wide threw %d\n", v); }
  return 0;
}
