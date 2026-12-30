// The limits of size_t, ptrdiff_t, intptr_t and uintptr_t have those types: C++ takes them with a value of the type.
// covers: h:stdint.h
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <type_traits>

int main() {
  std::size_t n = 5;
  std::ptrdiff_t d = 5;
  std::intptr_t i = 5;
  std::uintptr_t u = 5;
  printf("%zu %zu\n", std::min(n, SIZE_MAX), std::max(n, (std::size_t)0));
  printf("%td %zd %zu\n", std::min(d, PTRDIFF_MAX), (std::ptrdiff_t)std::min(i, INTPTR_MAX), (std::size_t)std::min(u, UINTPTR_MAX));
  printf("%d %d %d %d\n", std::is_same<decltype(SIZE_MAX), std::size_t>::value, std::is_same<decltype(PTRDIFF_MIN), std::ptrdiff_t>::value,
         std::is_same<decltype(INTPTR_MIN), std::intptr_t>::value, std::is_same<decltype(UINTPTR_MAX), std::uintptr_t>::value);
#if SIZE_MAX == 0xffffffff || SIZE_MAX == 0xffffffffffffffff
  puts("SIZE_MAX works in #if");
#endif
  return 0;
}
