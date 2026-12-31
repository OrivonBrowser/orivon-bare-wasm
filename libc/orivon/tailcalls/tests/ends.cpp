// A function that ends in a call and has a stack protector, as -fstack-protector-strong gives every function with an array: the check of the
// stack stands before the call and its arguments. Each shape here is a function that a tail call ends.
// build: eh
// flags: -O2 -fstack-protector-strong -std=c++17
// native: -Wno-attributes
// wasm: -foptimize-sibling-calls
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <pthread.h>
#include <string>
#include <vector>
#define APART __attribute__((noinline))

// What a logging library does for each category: rules that turn the levels on and off, then one call a level.
struct Category {
  const char *name; bool on[5];
  APART void set(int level, bool to) { on[level] = to; }
};
struct Rule { std::string start; int level; bool to; APART int pass(const char *name, int asked) const { return asked != level || std::strncmp(name, start.c_str(), start.size()) != 0 ? 0 : to ? 1 : -1; } };
struct Registry {
  std::vector<Rule> sets[2]; std::map<std::string, int> known;
  APART int value(const Category *category) const { auto at = known.find(category->name); return at == known.end() ? 1 : at->second; }
};
static Registry registry;
APART void filter(Category *category) {
  int level = registry.value(category);
  bool debug = level == 0, info = debug || level == 4, warning = info || level == 1, critical = warning || level == 2;
  char copy[32]; std::strncpy(copy, category->name, sizeof copy - 1); copy[31] = 0;
  if (std::strcmp(copy, "qt") == 0 || std::strncmp(copy, "qt.", 3) == 0) debug = false;
  for (const auto &rules : registry.sets) for (const auto &rule : rules) {
    int said = rule.pass(copy, 0); if (said != 0) debug = said > 0;
    said = rule.pass(copy, 4); if (said != 0) info = said > 0;
    said = rule.pass(copy, 1); if (said != 0) warning = said > 0;
    said = rule.pass(copy, 2); if (said != 0) critical = said > 0;
  }
  category->set(0, debug); category->set(4, info); category->set(1, warning); category->set(2, critical);
}

// The sum of what `text` holds, read through an array: what makes the compiler guard the function.
#define GUARDED(text) char room[64]; std::memcpy(room, text, std::strlen(text) + 1); int sum = 0; for (char *at = room; *at; at++) sum += *at
APART int none() { return 7; }
APART int one(int a) { return a + 1; }
APART long long wide(long long a, double b, float c, int d) { return a * 2 + (long long)b + (long long)c + d; }
APART double real(double a, float b) { return a * b; }
struct Big { int values[6]; };
APART int big(Big value, int a) { return value.values[5] + a; }
APART Big made(int a) { return {{a, a + 1, a + 2, a + 3, a + 4, a + 5}}; }
APART int many(const char *format, ...) { char out[64]; va_list list; va_start(list, format); std::vsnprintf(out, sizeof out, format, list); va_end(list); return std::printf("%s\n", out); }
struct Shape { virtual int area(int by) { return by; } virtual ~Shape() = default; };
struct Square : Shape { int side; explicit Square(int s) : side(s) {} APART int area(int by) override { return side * side * by; } };

APART int ends_none(const char *text) { { GUARDED(text); if (sum == 0) return 0; } return none(); }
APART int ends_one(const char *text) { int kept; { GUARDED(text); kept = sum; } return one(kept); }
APART long long ends_wide(const char *text, long long a) { int kept; { GUARDED(text); kept = sum; } return wide(a, kept, 1.5f, kept & 3); }
APART double ends_real(const char *text) { int kept; { GUARDED(text); kept = sum; } return real(kept, 0.5f); }
APART int ends_pointer(const char *text, int (*to)(int)) { int kept; { GUARDED(text); kept = sum; } return to(kept); }
APART int ends_virtual(const char *text, Shape *shape) { int kept; { GUARDED(text); kept = sum; } return shape->area(kept); }
// A structure handed on by value is no tail call: its copy lies in the frame that one gives up (by-value.cpp).
APART __attribute__((disable_tail_calls)) int ends_big(const char *text, const Big &value) { int kept; { GUARDED(text); kept = sum; } return big(value, kept); }
APART Big ends_made(const char *text) { int kept; { GUARDED(text); kept = sum; } return made(kept); }
APART int ends_many(const char *text) { int kept; { GUARDED(text); kept = sum; } return many("%d %s", kept, "given"); }
APART int ends_either(const char *text) { int kept; { GUARDED(text); kept = sum; } return kept & 1 ? one(kept) : (int)wide(kept, 1, 1, 1); }
APART int ends_caught(const char *text, int (*to)(int)) { try { return ends_pointer(text, to); } catch (int what) { return -what; } }
APART int throws(int a) { throw a; }
// Two functions that hand on to each other.
APART int even(const char *text, int left);
APART int odd(const char *text, int left) { int kept; { GUARDED(text); kept = sum; } if (left == 0) return kept; return even(text, left - 1); }
APART int even(const char *text, int left) { int kept; { GUARDED(text); kept = sum; } if (left == 0) return -kept; return odd(text, left - 1); }
// A call through a type with another number of arguments.
typedef int (*Three)(int, int, int);
APART int ends_cast(const char *text, Three to) { int kept; { GUARDED(text); kept = sum; } return to(kept, 2, 3); }

static void all() {
  registry.known = {{"app", 0}, {"qt.debugged", 0}, {"quiet", 3}};
  registry.sets[0] = {{"app.", 4, false}, {"qt.wa", 0, true}}; registry.sets[1] = {{"app.net", 4, true}, {"quiet", 2, true}};
  for (const char *name : {"app", "app.net", "app.disk", "qt", "qt.debugged", "qt.wayland", "quiet", "else"}) {
    Category category{name, {}}; filter(&category);
    std::printf("%s: %d %d %d %d\n", name, category.on[0], category.on[4], category.on[1], category.on[2]);
  }
  Square square(3); Shape plain;
  std::printf("none %d one %d wide %lld real %g\n", ends_none("a"), ends_one("ab"), ends_wide("abc", 1LL << 40), ends_real("abc"));
  std::printf("pointer %d virtual %d %d\n", ends_pointer("b", one), ends_virtual("b", &square), ends_virtual("b", &plain));
  Big value = ends_made("c"); std::printf("big %d made %d %d\n", ends_big("c", value), value.values[0], value.values[5]);
  std::printf("many %d either %d %d\n", ends_many("d"), ends_either("a"), ends_either("b"));
  std::printf("caught %d %d\n", ends_caught("e", one), ends_caught("e", throws));
  std::printf("each other %d %d\n", even("f", 2000), even("f", 2001));
  std::printf("cast %d\n", ends_cast("g", (Three)(void *)one));
  std::function<int(int)> held = [&](int a) { return ends_pointer("h", one) + a; }; std::printf("held %d\n", held(1));
}
int main() {
  all();
  pthread_t thread; pthread_create(&thread, nullptr, [](void *) -> void * { all(); return nullptr; }, nullptr); pthread_join(thread, nullptr);
}
