// IN6_IS_ADDR_V4COMPAT reads all four last bytes, and realpath answers one slash for the root however it is written.
// covers: f:realpath h:netinet/in.h
#include <limits.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
  for (int byte = 12; byte < 16; byte++) {
    struct in6_addr a = { 0 };
    a.s6_addr[byte] = 1;
    printf("byte %d set to 1: %d\n", byte, !!IN6_IS_ADDR_V4COMPAT(&a));
  }
  struct in6_addr two = { 0 };
  two.s6_addr[15] = 2;
  printf("::2 %d\n", !!IN6_IS_ADDR_V4COMPAT(&two));
  const char *roots[] = { "/", "//", "///", "//..", "//tmp/..", "//tmp" };
  for (int i = 0; i < 6; i++) {
    char out[PATH_MAX];
    printf("%s -> %s\n", roots[i], realpath(roots[i], out) ? out : "error");
  }
  return 0;
}
