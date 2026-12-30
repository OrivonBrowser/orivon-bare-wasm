// build: eh
// flags: -std=c++20 -O2
// limit: 240
// covers:
#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <coroutine>
#include <cstdio>
#include <future>
#include <latch>
#include <mutex>
#include <semaphore>
#include <shared_mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>
using namespace std::chrono_literals;
#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)

struct Gen { struct promise_type { int v; std::exception_ptr e; Gen get_return_object() { return {std::coroutine_handle<promise_type>::from_promise(*this)}; } std::suspend_always initial_suspend() { return {}; } std::suspend_always final_suspend() noexcept { return {}; } std::suspend_always yield_value(int x) { v = x; return {}; } void return_void() {} void unhandled_exception() { e = std::current_exception(); } }; std::coroutine_handle<promise_type> h; ~Gen() { h.destroy(); } bool next() { h.resume(); if (h.promise().e) std::rethrow_exception(h.promise().e); return !h.done(); } };
static Gen count(int n) { for (int i = 0; i < n; i++) co_yield i; if (n == 5) throw std::string("five"); }
struct Task { struct promise_type { std::coroutine_handle<> waiter = std::noop_coroutine(); int v = 0; Task get_return_object() { return Task{std::coroutine_handle<promise_type>::from_promise(*this)}; } std::suspend_always initial_suspend() noexcept { return {}; } struct F { bool await_ready() noexcept { return false; } std::coroutine_handle<> await_suspend(std::coroutine_handle<promise_type> h) noexcept { return h.promise().waiter; } void await_resume() noexcept {} }; F final_suspend() noexcept { return {}; } void return_value(int x) { v = x; } void unhandled_exception() {} }; std::coroutine_handle<promise_type> h; bool await_ready() { return false; } std::coroutine_handle<> await_suspend(std::coroutine_handle<> w) { h.promise().waiter = w; return h; } int await_resume() { return h.promise().v; } };
// symmetric transfer must not grow the stack
static Task one() { co_return 1; }
static Task sum(int n) { int s = 0; for (int i = 0; i < n; i++) { Task t = one(); s += co_await t; t.h.destroy(); } co_return s; }
struct Hop { std::thread *t; bool await_ready() { return false; } void await_suspend(std::coroutine_handle<> h) { *t = std::thread([h] { h.resume(); }); } std::thread::id await_resume() { return std::this_thread::get_id(); } };
static Task hop(std::thread *t, std::thread::id *a) { *a = co_await Hop{t}; co_return 9; }

int main() {
  for (auto n : {3, 5}) { try { Gen g = count(n); while (g.next()) printf("%d", g.h.promise().v); SAY(" done"); } catch (std::string &s) { SAY(" threw %s", s.c_str()); } }
  { Task t = sum(1000000); t.h.resume(); SAY("symmetric %d", t.h.promise().v); t.h.destroy(); }
  { std::thread th; std::thread::id other; Task t = hop(&th, &other); t.h.resume(); th.join(); SAY("hopped %d %d", other != std::this_thread::get_id(), t.h.promise().v); t.h.destroy(); }

  { std::atomic<int> loops{0}; std::jthread j([&](std::stop_token st) { while (!st.stop_requested()) { loops++; std::this_thread::sleep_for(1ms); } SAY("stopped"); }); while (!loops) std::this_thread::yield(); }
  { std::mutex m; std::condition_variable_any cv; std::unique_lock l(m, std::defer_lock);
    std::jthread j([&](std::stop_token st) { std::unique_lock l(m); bool r = cv.wait(l, st, [] { return false; }); SAY("wait with token ended %d %d", r, st.stop_requested()); });
    std::this_thread::sleep_for(20ms); }
  { std::stop_source s; int n = 0; std::stop_callback a(s.get_token(), [&] { n += 1; }); { std::stop_callback b(s.get_token(), [&] { n += 10; }); } s.request_stop(); s.request_stop(); std::stop_callback c(s.get_token(), [&] { n += 100; }); SAY("callbacks %d", n); }

  { std::counting_semaphore<8> s(0); std::binary_semaphore b(0); std::thread t([&] { for (int i = 0; i < 1000; i++) s.acquire(); b.release(); }); for (int i = 0; i < 1000; i++) { while (false) {} s.release(); std::this_thread::yield(); if (i % 8 == 7) std::this_thread::sleep_for(100us); } b.acquire(); t.join(); SAY("semaphore 1000"); SAY("try %d for %d", s.try_acquire(), s.try_acquire_for(30ms)); auto t0 = std::chrono::steady_clock::now(); bool r = b.try_acquire_until(std::chrono::system_clock::now() + 50ms); auto d = std::chrono::steady_clock::now() - t0; SAY("until %d %d", r, d >= 45ms && d < 2s); }
  { std::latch go(8); std::atomic<int> n{0}, phases{0}; std::barrier bar(8, [&]() noexcept { phases++; }); std::vector<std::jthread> v; for (int i = 0; i < 8; i++) v.emplace_back([&] { go.arrive_and_wait(); for (int k = 0; k < 500; k++) { n++; bar.arrive_and_wait(); } }); v.clear(); SAY("latch+barrier %d %d", n.load(), phases.load()); }
  { std::atomic<int> a{0}; std::atomic<bool> big{false}; std::thread t([&] { a.wait(0); big = true; big.notify_one(); }); std::this_thread::sleep_for(10ms); a = 1; a.notify_all(); big.wait(false); t.join(); SAY("atomic wait"); }
  { struct P { int x, y; }; std::atomic<P> ap{P{0, 0}}; std::vector<std::thread> v; for (int i = 0; i < 4; i++) v.emplace_back([&] { for (int k = 0; k < 20000; k++) { P o = ap.load(); while (!ap.compare_exchange_weak(o, P{o.x + 1, o.y - 1})) {} } }); for (auto &t : v) t.join(); P r = ap; SAY("struct atomic %d %d lockfree %d", r.x, r.y, (int)ap.is_lock_free()); }
  { std::atomic<double> d{0}; std::atomic<long long> ll{0}; std::vector<std::thread> v; for (int i = 0; i < 4; i++) v.emplace_back([&] { for (int k = 0; k < 20000; k++) { d.fetch_add(1); ll += 1LL << 33; } }); for (auto &t : v) t.join(); SAY("double %.0f ll %lld", d.load(), ll.load() >> 33); }
  { std::shared_mutex m; std::atomic<int> readers{0}, maxr{0}; std::latch in(3); std::vector<std::thread> v; for (int i = 0; i < 3; i++) v.emplace_back([&] { std::shared_lock l(m); int r = ++readers; int o = maxr; while (o < r && !maxr.compare_exchange_weak(o, r)) {} in.arrive_and_wait(); readers--; }); for (auto &t : v) t.join(); SAY("readers at once %d", maxr.load()); std::unique_lock l(m); std::thread([&] { SAY("try shared %d", (int)m.try_lock_shared()); }).join(); }
  { std::shared_timed_mutex m; m.lock(); std::thread([&] { auto t0 = std::chrono::steady_clock::now(); bool r = m.try_lock_shared_for(50ms); SAY("shared timed %d %d", r, std::chrono::steady_clock::now() - t0 >= 45ms); }).join(); m.unlock(); }
  { std::recursive_timed_mutex m; m.lock(); m.lock(); std::thread([&] { SAY("recursive other %d", (int)m.try_lock_for(10ms)); }).join(); m.unlock(); m.unlock(); std::thread([&] { bool r = m.try_lock_until(std::chrono::system_clock::now() + 10ms); SAY("recursive free %d", r); if (r) m.unlock(); }).join(); }
  { std::mutex a, b, c; std::atomic<int> n{0}; std::vector<std::thread> v; v.emplace_back([&] { for (int i = 0; i < 3000; i++) { std::scoped_lock l(a, b, c); n++; } }); v.emplace_back([&] { for (int i = 0; i < 3000; i++) { std::scoped_lock l(c, b, a); n++; } }); v.emplace_back([&] { for (int i = 0; i < 3000; i++) { std::scoped_lock l(b, a, c); n++; } }); for (auto &t : v) t.join(); SAY("scoped %d", n.load()); }
  { std::condition_variable cv; std::mutex m; std::unique_lock l(m); auto t0 = std::chrono::steady_clock::now(); auto r = cv.wait_for(l, 60ms); auto d = std::chrono::steady_clock::now() - t0; SAY("cv timeout %d %d", r == std::cv_status::timeout, d >= 55ms && d < 2s); r = cv.wait_until(l, std::chrono::system_clock::now() - 1s); SAY("cv past %d", r == std::cv_status::timeout); }
  { auto t0 = std::chrono::steady_clock::now(); std::this_thread::sleep_until(std::chrono::system_clock::now() + 100ms); SAY("sleep_until %d", std::chrono::steady_clock::now() - t0 >= 95ms); }
  { std::packaged_task<int(int)> p([](int x) { return x * 2; }); auto f = p.get_future(); SAY("wait %d", f.wait_for(5ms) == std::future_status::timeout); std::thread t(std::move(p), 21); auto s = f.share(); SAY("%d %d", s.get(), s.get()); t.join(); }
  SAY("hc %d", std::thread::hardware_concurrency() > 0);
}
