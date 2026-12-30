// build: eh
// flags: -std=c++20
// limit: 240
// covers:
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <future>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <typeinfo>
#include <vector>

#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
struct Noisy { const char *n; Noisy(const char *n) : n(n) {} ~Noisy() { SAY("  gone %s uncaught=%d", n, std::uncaught_exceptions()); } };
struct Base { virtual ~Base() {} int b = 1; };
struct Other { virtual ~Other() {} int o = 2; };
struct Both : virtual Base, Other { int d = 3; };
struct Err : std::runtime_error { int code; Err(const char *w, int c) : std::runtime_error(w), code(c) {} };

static int cmp(const void *a, const void *b) { if (*(const int *)a == 7 || *(const int *)b == 7) throw Err("seven", 7); return *(const int *)a - *(const int *)b; }

static int tries;
struct Once { Once() { if (++tries < 3) throw Err("not yet", tries); } };
static void local_static() { static Once o; SAY("local static made on try %d", tries); }

int main() {
  std::exception_ptr p;
  std::thread([&] { try { Noisy n("in thread"); throw Err("from thread", 5); } catch (...) { p = std::current_exception(); } }).join();
  try { std::rethrow_exception(p); } catch (const Err &e) { SAY("caught %s %d", e.what(), e.code); }
  p = nullptr;

  auto f = std::async(std::launch::async, [] () -> int { throw Both(); });
  try { f.get(); } catch (Other &o) { SAY("async Other %d Base %d", o.o, dynamic_cast<Base &>(o).b); }
  auto g = std::async(std::launch::deferred, [] () -> int { throw std::string("deferred"); });
  try { g.get(); } catch (std::string &s) { SAY("%s", s.c_str()); }

  std::promise<int> pr; auto fu = pr.get_future(); { std::promise<int> dead = std::move(pr); }
  try { fu.get(); } catch (std::future_error &e) { SAY("broken promise %d", e.code() == std::future_errc::broken_promise); }

  try { try { throw Err("inner", 1); } catch (...) { std::throw_with_nested(std::logic_error("outer")); } }
  catch (std::logic_error &e) { SAY("%s", e.what()); try { std::rethrow_if_nested(e); } catch (Err &i) { SAY("nested %s", i.what()); } }

  int v[] = {5, 3, 7, 1};
  try { qsort(v, 4, sizeof *v, cmp); } catch (Err &e) { SAY("through qsort: %s", e.what()); }

  static std::once_flag flag; static int n;
  for (int i = 0; i < 4; i++) try { std::call_once(flag, [] { if (++n < 3) throw Err("once", n); SAY("once ran at %d", n); }); SAY("call %d done", i); } catch (Err &e) { SAY("once threw %d", e.code); }
  for (int i = 0; i < 4; i++) try { local_static(); } catch (Err &e) { SAY("static threw %d", e.code); }

  // many threads, many throws at once
  std::atomic<int> caught{0};
  { std::vector<std::thread> t; for (int i = 0; i < 8; i++) t.emplace_back([&, i] { for (int k = 0; k < 2000; k++) { try { try { Both b; b.d = i * 100000 + k; throw b; } catch (Other &) { throw; } } catch (Base &x) { if (dynamic_cast<Both &>(x).d == i * 100000 + k) caught++; } } }); for (auto &x : t) x.join(); }
  SAY("caught %d", caught.load());

  volatile size_t huge = SIZE_MAX - 4096;
  { char *volatile big = new (std::nothrow) char[huge]; SAY("nothrow %d", big == nullptr); }
  static int handler; std::set_new_handler([] { if (++handler == 3) std::set_new_handler(nullptr); });
  try { void *volatile q = operator new(huge); (void)q; } catch (std::bad_alloc &) { SAY("bad_alloc after handler ran %d", handler); }

  try { std::vector<int>().at(1); } catch (std::out_of_range &) { SAY("out_of_range"); }
  try { std::stoi("zz"); } catch (std::invalid_argument &) { SAY("invalid_argument"); }
  try { std::thread().join(); } catch (std::system_error &e) { SAY("join: %d %s", e.code() == std::errc::invalid_argument, e.code().category() == std::generic_category() ? "generic" : "system"); }
  try { std::mutex m; std::unique_lock<std::mutex> l(m); l.lock(); } catch (std::system_error &e) { SAY("relock %d", e.code() == std::errc::resource_deadlock_would_occur); }
  try { Base b; (void)dynamic_cast<Both &>(b); } catch (std::bad_cast &) { SAY("bad_cast"); }
  try { Base *b = nullptr; SAY("%s", typeid(*b).name()); } catch (std::bad_typeid &) { SAY("bad_typeid"); }
  try { throw 42; } catch (long) { SAY("long"); } catch (int i) { SAY("int %d", i); }
  try { static Both b; throw &b; } catch (Base *bp) { SAY("pointer %d", bp->b); }
  try { throw nullptr; } catch (int *ip) { SAY("nullptr %d", ip == nullptr); }

  std::set_terminate([] { auto c = std::current_exception(); try { if (c) std::rethrow_exception(c); } catch (std::exception &e) { SAY("terminate with %s", e.what()); } _Exit(3); });
  std::thread([] { throw Err("nobody catches", 0); }).join();
  SAY("not here");
}
