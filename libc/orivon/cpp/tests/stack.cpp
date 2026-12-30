// build: eh
// limit: 240
// covers:
#include <cstdio>
#include <exception>
#include <map>
#include <memory>
#include <string>
#include <thread>
#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
struct Node { std::unique_ptr<Node> next; };
struct Tree { Tree *l, *r; };
__attribute__((noinline)) static int down(int n) { volatile char pad[16]; pad[0] = n; return n == 0 ? 0 : down(n - 1) + 1 + pad[0] - (char)n; }
static void deep_throw(int n) { if (n == 0) throw 1; struct D { ~D() {} } d; deep_throw(n - 1); }
static void work() {
  SAY("recursion %d", down(5000));
  try { deep_throw(5000); } catch (int) { SAY("threw through 5000 frames"); }
  { auto head = std::make_unique<Node>(); Node *t = head.get(); for (int i = 0; i < 5000; i++) { t->next = std::make_unique<Node>(); t = t->next.get(); } }
  SAY("list of 5000 destroyed");
}
int main() {
  work();
  std::thread(work).join();
  { std::map<int, int> m; for (int i = 0; i < 1000000; i++) m[i] = i; SAY("map %zu", m.size()); }
  SAY("end");
}
