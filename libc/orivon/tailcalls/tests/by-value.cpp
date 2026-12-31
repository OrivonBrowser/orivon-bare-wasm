// A call in the last place of a function that hands on a structure by value: the called function writes to its own stack first, and only then
// reads what it was given. And the calls that must leave no frame behind, which still do not: [[clang::musttail]] and coroutines.
// build: eh
// flags: -O2 -std=c++20
// native: -Wno-attributes
#include <array>
#include <atomic>
#include <coroutine>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <pthread.h>
#include <string>
#include <utility>
#define APART __attribute__((noinline))

// Writes over the stack below the frame of whoever calls it.
#define ROOM volatile int room[96]; for (int i = 0; i < 96; i++) room[i] = -1 - i; asm volatile("" : : "r"(room) : "memory")

struct Point { int x, y; };
struct Rect { int a, b, c, d; };
struct Mixed { double real; char text[3]; long long wide; short small; };
struct Large { int values[200]; };
struct alignas(64) Lined { int values[20]; };
struct One { double only; };
struct Held { std::string text; int number; };
union Either { int number[3]; double real; };

APART int point(Point p) { ROOM; return p.x * 10 + p.y; }
APART int rect(Rect r) { ROOM; return r.a * 1000 + r.b * 100 + r.c * 10 + r.d; }
APART double mixed(int before, Mixed m, int after) { ROOM; return before + m.real + m.text[0] + m.text[2] + (double)m.wide + m.small + after; }
APART int large(Large l) { ROOM; int sum = 0; for (int value : l.values) sum += value; return sum; }
APART int lined(Lined l) { ROOM; bool on = (reinterpret_cast<unsigned long>(&l) & 63) == 0; return on ? l.values[0] + l.values[19] : -1; }
APART double one(One o) { ROOM; return o.only; }
APART int either(Either e) { ROOM; return e.number[0] + e.number[2]; }
APART int two(Rect r, Rect s) { ROOM; return r.a + s.d * 10; }
APART int held(Held h) { ROOM; return (int)h.text.size() + h.number; }
APART int many(int count, ...) { ROOM; va_list list; va_start(list, count); int sum = 0; for (; count > 0; count--) { Rect r = va_arg(list, Rect); sum += r.a + r.d; } va_end(list); return sum; }

APART int to_point(const Point &p) { return point(p); }
APART int to_rect(const Rect &r) { return rect(r); }
APART double to_mixed(const Mixed &m) { return mixed(1, m, 2); }
APART int to_large(const Large &l) { return large(l); }
APART int to_lined(const Lined &l) { return lined(l); }
APART double to_one(const One &o) { return one(o); }
APART int to_either(const Either &e) { return either(e); }
APART int to_two(const Rect &r, const Rect &s) { return two(s, r); }
APART int to_held(const Held &h) { return held(h); }
APART int to_many(const Rect &r) { return many(2, r, r); }
APART int to_chosen(bool first, const Rect &r, const Rect &s) { return rect(first ? r : s); }
APART int to_pointer(int (*to)(Rect), const Rect &r) { return to(r); }
APART int to_changed(Rect r) { r.a++; std::swap(r.b, r.c); return rect(r); }
APART int to_last(const Rect *list, int count) { for (; count > 1; count--) list++; return rect(*list); }
APART int to_either_way(const Rect &r, int how) { switch (how) { case 0: return rect(r); case 1: return rect({how, how, how, how}); default: return to_changed(r); } }
// Two that hand the structure to and fro.
APART int back(Rect r, int left);
APART int forth(Rect r, int left) { if (left == 0) return rect(r); r.d ^= 1; return back(r, left - 1); }
APART int back(Rect r, int left) { if (left == 0) return rect(r); r.c ^= 2; return forth(r, left - 1); }

struct Widget {
  int seen = 0; virtual ~Widget() = default;
  APART virtual int update(Rect r) { ROOM; seen++; return rect(r); }
  APART int update_all(const Rect &r) { return update(r); }
  template <class To> APART int with(To to, const Rect &r) const { return to(r); }
};
struct Other : Widget { APART int update(Rect r) override { ROOM; return -rect(r); } };

// 0, 1, 2, ... to `left`, each by a call that has to be the last thing of its function.
APART long long odd(long long sum, int left);
APART long long even(long long sum, int left) { if (left == 0) return sum; [[clang::musttail]] return odd(sum + left, left - 1); }
APART long long odd(long long sum, int left) { if (left == 0) return -sum; [[clang::musttail]] return even(sum + left, left - 1); }

struct Task {
  struct promise_type {
    int value = 0; std::coroutine_handle<> next;
    Task get_return_object() { return {std::coroutine_handle<promise_type>::from_promise(*this)}; }
    std::suspend_always initial_suspend() noexcept { return {}; }
    struct Final { bool await_ready() noexcept { return false; } std::coroutine_handle<> await_suspend(std::coroutine_handle<promise_type> self) noexcept { return self.promise().next; } void await_resume() noexcept {} };
    Final final_suspend() noexcept { return {}; }
    void return_value(int v) { value = v; } void unhandled_exception() {}
  };
  std::coroutine_handle<promise_type> handle;
  Task(std::coroutine_handle<promise_type> h) : handle(h) {} Task(Task &&from) : handle(std::exchange(from.handle, {})) {} ~Task() { if (handle) handle.destroy(); }
  bool await_ready() { return false; }
  std::coroutine_handle<> await_suspend(std::coroutine_handle<> from) { handle.promise().next = from; return handle; }
  int await_resume() { return handle.promise().value; }
};
APART Task part(Rect r) { co_return r.a + r.d; }
APART Task whole(int turns) { int sum = 0; for (int i = 0; i < turns; i++) sum = (sum + co_await part({i, 0, 0, 1})) % 1000003; co_return sum; }

static void all() {
  Rect r{1, 2, 3, 4}, s{5, 6, 7, 8}; Rect list[3] = {r, s, {9, 1, 9, 1}};
  Mixed m{0.5, {1, 2, 3}, 1LL << 40, -7}; Large l; for (int i = 0; i < 200; i++) l.values[i] = i; Lined n{}; n.values[0] = 3; n.values[19] = 4; Either e; e.number[0] = 6; e.number[1] = 0; e.number[2] = 7;
  std::printf("point %d rect %d mixed %.1f large %d lined %d\n", to_point({7, 8}), to_rect(r), to_mixed(m), to_large(l), to_lined(n));
  std::printf("one %g either %d two %d held %d many %d\n", to_one({2.5}), to_either(e), to_two(r, s), to_held({"four", 5}), to_many(r));
  std::printf("chosen %d %d pointer %d changed %d last %d\n", to_chosen(true, r, s), to_chosen(false, r, s), to_pointer(rect, s), to_changed(r), to_last(list, 3));
  std::printf("each way %d %d %d to and fro %d %d\n", to_either_way(r, 0), to_either_way(r, 1), to_either_way(r, 2), forth(r, 5), back(s, 1000));
  Widget w; Other o; int first = w.update_all(r); std::printf("virtual %d %d seen %d\n", first, o.update_all(r), w.seen);
  std::function<int(Rect)> held_by = rect; std::printf("with %d %d\n", w.with(held_by, s), w.with([](Rect each) { ROOM; return each.c; }, s));
}
int main() {
  all();
  pthread_t thread; pthread_create(&thread, nullptr, [](void *) -> void * { all(); return nullptr; }, nullptr); pthread_join(thread, nullptr);
  std::printf("must %lld %lld\n", even(0, 1000000), odd(0, 1000000));
  Task task = whole(1000000); task.handle.promise().next = std::noop_coroutine(); task.handle.resume(); std::printf("awaits %d\n", task.handle.promise().value);
}
