// An IPv6 address with its interface by name, as a server or a discovery protocol writes a link-local one: read and printed.
// covers: f:getaddrinfo
#include <arpa/inet.h>
#include <net/if.h>
#include <netdb.h>
#include <stdio.h>

int main (void) {
  struct addrinfo hints = { .ai_family = AF_INET6, .ai_flags = AI_NUMERICHOST }, *found = NULL;
  int error = getaddrinfo("ff02::1%lo", "1234", &hints, &found);
  printf("read by name: %d, the loopback's number: %d\n", error == 0,
    error == 0 && ((struct sockaddr_in6 *)found->ai_addr)->sin6_scope_id == if_nametoindex("lo"));
  printf("an interface there is not: %d\n", getaddrinfo("ff02::1%nosuch0", "1234", &hints, &found) != 0);
  struct sockaddr_in6 address = { .sin6_family = AF_INET6, .sin6_scope_id = if_nametoindex("lo") };
  inet_pton(AF_INET6, "ff02::1", &address.sin6_addr);
  char host[128], port[16];
  error = getnameinfo((void *)&address, sizeof address, host, sizeof host, port, sizeof port, NI_NUMERICHOST | NI_NUMERICSERV);
  printf("printed: %d %s\n", error, host);
  return 0;
}
