// The address families no network stack here has: socket() as a Linux kernel built without them answers.
// linux: no, which of them a computer's kernel has loaded varies from one to the next
#define _GNU_SOURCE
#include <sys/socket.h>
#include <unistd.h>
#include "say.h"

int main(void) {
  static const struct { const char *name; int family; } families[] = {
    { "AF_APPLETALK", AF_APPLETALK }, { "AF_ATMPVC", AF_ATMPVC }, { "AF_ATMSVC", AF_ATMSVC }, { "AF_BLUETOOTH", AF_BLUETOOTH },
    { "AF_KCM", AF_KCM }, { "AF_PPPOX", AF_PPPOX }, { "AF_QIPCRTR", AF_QIPCRTR }, { "AF_SMC", AF_SMC }, { "AF_VSOCK", AF_VSOCK },
  };
  for (unsigned i = 0; i < sizeof families / sizeof *families; i++)
    SAY(families[i].name, socket(families[i].family, SOCK_STREAM, 0));
  printf("AF_FILE is AF_UNIX %d, AF_ROUTE is AF_NETLINK %d\n", AF_FILE == AF_UNIX, AF_ROUTE == AF_NETLINK);
  return 0;
}
