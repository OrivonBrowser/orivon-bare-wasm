// build: eh
// covers:
// limit: 240
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <vector>
static void on_terminate() {
  try { if (auto p = std::current_exception()) std::rethrow_exception(p); puts("handler: no exception"); }
  catch (std::exception &e) { printf("handler: %s\n", e.what()); }
  fflush(stdout); _Exit(3);
}
int main() {
  std::set_terminate(on_terminate);
  puts("start"); fflush(stdout);
  throw std::runtime_error("nobody catches");
}
