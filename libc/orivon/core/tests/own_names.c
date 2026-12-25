// A program's own functions may carry the names the C library uses inside for its table of services, as HAProxy's
// get_entry does, while it also looks a service up.
#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>

int services = 3;
int get_entry(int n) { return n + services; }
int add_entry(int n) { return n + 1; }
void init_services(void) { services = 4; }

int main(void) {
  struct servent *found = getservbyname("smtp", "tcp");
  init_services();
  printf("%d %d %d\n", found ? ntohs(found->s_port) : -1, get_entry(1), add_entry(1));
  return 0;
}
