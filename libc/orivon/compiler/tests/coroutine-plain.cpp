// A coroutine that hands on to the next one (symmetric transfer) in a file compiled without optimisation: 100,000 in a loop that awaits what is
// ready, which leaves no frame behind, a chain, and an exception that passes through three of them.
// build: eh
// flags: -O0 -std=c++20
// native: -O2
#include <coroutine>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>

static int alive;
struct Noted { Noted() { alive++; } ~Noted() { alive--; } };

template <class T> struct Task {
	struct promise_type {
		std::coroutine_handle<> then = std::noop_coroutine();
		std::exception_ptr error;
		T value{};
		Noted noted;
		Task get_return_object() { return Task(std::coroutine_handle<promise_type>::from_promise(*this)); }
		std::suspend_always initial_suspend() noexcept { return {}; }
		struct Final {
			bool await_ready() noexcept { return false; }
			std::coroutine_handle<> await_suspend(std::coroutine_handle<promise_type> h) noexcept { return h.promise().then; }
			void await_resume() noexcept {}
		};
		Final final_suspend() noexcept { return {}; }
		void return_value(T v) { value = std::move(v); }
		void unhandled_exception() { error = std::current_exception(); }
	};
	std::coroutine_handle<promise_type> handle;
	explicit Task(std::coroutine_handle<promise_type> h) : handle(h) {}
	Task(Task &&other) noexcept : handle(std::exchange(other.handle, {})) {}
	~Task() { if (handle) handle.destroy(); }
	bool await_ready() { return false; }
	std::coroutine_handle<> await_suspend(std::coroutine_handle<> h) { handle.promise().then = h; return handle; }
	T await_resume() {
		if (handle.promise().error) std::rethrow_exception(handle.promise().error);
		return std::move(handle.promise().value);
	}
	T run() { handle.resume(); return await_resume(); }
};

static Task<int> one(int i) { co_return i & 1; }
static Task<long> sum(int n) {
	long all = 0;
	for (int i = 0; i < n; i++) all += co_await one(i);
	co_return all;
}
static Task<std::string> bad(int at) {
	Noted kept;
	if (at == 0) throw std::runtime_error("from the last");
	std::string s = co_await bad(at - 1);
	co_return s + "!";
}
static Task<std::string> caught() {
	std::string said;
	try { said = co_await bad(3); } catch (const std::exception &e) { said = e.what(); }
	co_return said + ", " + std::to_string(co_await sum(10));
}

int main() {
	printf("sum %ld\n", sum(100000).run());
	printf("caught %s\n", caught().run().c_str());
	printf("alive %d\n", alive);
}
