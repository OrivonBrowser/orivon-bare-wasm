// Stand-ins for what the C library and libuv do not give yet, so that libudx can be judged before they do. Link with
// -Wl,--wrap=setsockopt -Wl,--wrap=getsockopt. Each prints its name once when it runs.
// - IP_TTL is refused by the C library, and libudx asserts on it.
// - The interfaces of the computer are not to be had: libuv leaves out uv_interface_addresses, and there is no if_indextoname.
#include <errno.h>
#include <uv.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>

int __real_setsockopt(int fd, int level, int name, const void *value, socklen_t length);

int __wrap_setsockopt(int fd, int level, int name, const void *value, socklen_t length) {
  if (level == IPPROTO_IP && name == IP_TTL) {
    static int told;
    if (!told++) fputs("STAND-IN: setsockopt-ip-ttl\n", stderr);
    level = SOL_SOCKET;
    name = SO_TTL;
  }
  return __real_setsockopt(fd, level, name, value, length);
}

#define STAND_IN(name) do { static int told; if (!told++) fputs("STAND-IN: " name "\n", stderr); } while (0)

int uv_interface_addresses(uv_interface_address_t **addresses, int *count) {
  STAND_IN("uv-interface-addresses");
  *addresses = 0;
  *count = 0;
  return UV_ENOSYS;
}

void uv_free_interface_addresses(uv_interface_address_t *addresses, int count) {}

char *if_indextoname(unsigned index, char *name) {
  STAND_IN("if-indextoname");
  errno = ENXIO;
  return 0;
}

int __real_getsockopt(int fd, int level, int name, void *value, socklen_t *length);

int __wrap_getsockopt(int fd, int level, int name, void *value, socklen_t *length) {
  if (level == IPPROTO_IP && name == IP_TTL) {
    level = SOL_SOCKET;
    name = SO_TTL;
  }
  return __real_getsockopt(fd, level, name, value, length);
}
