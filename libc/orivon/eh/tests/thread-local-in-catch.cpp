// build: eh
// A thread_local that is made by code or has a destructor, used where an exception is being handled: in a catch block, in a
// nested one, in a function that is inlined there, in a destructor that runs while the stack is unwound, and in a second thread.
#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>
struct Ends {
	const char *text;
	Ends(const char *t) : text(t) {}
	~Ends() { printf("ends: %s\n", text); }
};
static thread_local Ends constant("constant");
static thread_local std::string made(40, 'm');
thread_local std::string shared = std::string("made by ") + "code";
template <class T> struct Holder { static thread_local T value; };
template <class T> thread_local T Holder<T>::value = T("of a template");
static thread_local int plain = 7;
struct Refuses { Refuses() { throw std::runtime_error("its constructor threw"); } int x; };
static Refuses &refusing() { static thread_local Refuses r; return r; }
static inline size_t length() { return made.size() + shared.size(); }
struct Unwound { ~Unwound() { shared += "!"; printf("while unwinding: %s %zu\n", shared.c_str(), length()); } };
static void one(int depth) {
	try { Unwound u; throw depth; }
	catch (int n) {
		constant.text = "changed in a catch block";
		printf("caught %d, %d %zu\n", n, plain++, length());
		try { if (depth) one(depth - 1); throw std::string("inner"); }
		catch (const std::string &s) { made += s; printf("%s: %s\n", s.c_str(), Holder<std::string>::value.c_str()); }
	}
	try { try { throw 1; } catch (...) { shared += "?"; throw; } }
	catch (int) { printf("again: %s\n", shared.c_str()); }
	try { throw 2; }
	catch (int) {
		try { refusing().x = 1; } catch (const std::exception &e) { puts(e.what()); }
	}
}
int main() {
	std::thread([] { one(1); }).join();
	one(2);
	std::thread([] { try { throw 3; } catch (int) { puts(made.c_str()); } }).join();
}
