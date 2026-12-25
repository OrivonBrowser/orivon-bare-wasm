/* The path a C library with getifaddrs takes, proven before there is one: this file is that getifaddrs, with a fixed list,
 * and is linked with src/unix/wasix.c built with UV_HAVE_GETIFADDRS. */
#include <ifaddrs.h>
#include <net/if.h>
#include <stdio.h>
#include <string.h>
#include <uv.h>

static struct sockaddr_in lo, eth, mask;
static struct ifaddrs list[4];
static int freed;

int getifaddrs(struct ifaddrs** out) {
  uv_ip4_addr("127.0.0.1", 0, &lo);
  uv_ip4_addr("10.1.2.3", 0, &eth);
  uv_ip4_addr("255.255.255.0", 0, &mask);
  list[0] = (struct ifaddrs) { &list[1], "lo", IFF_UP | IFF_RUNNING | IFF_LOOPBACK, (struct sockaddr*) &lo, (struct sockaddr*) &mask };
  list[1] = (struct ifaddrs) { &list[2], "down0", 0, (struct sockaddr*) &eth };
  list[2] = (struct ifaddrs) { &list[3], "none0", IFF_UP | IFF_RUNNING, NULL };
  list[3] = (struct ifaddrs) { NULL, "eth0", IFF_UP | IFF_RUNNING, (struct sockaddr*) &eth, NULL };
  *out = list;
  return 0;
}
void freeifaddrs(struct ifaddrs* p) { freed++; }

int main(void) {
  uv_interface_address_t* a;
  int n, i, ok;
  char s[64], m[64];

  ok = uv_interface_addresses(&a, &n) == 0 && n == 2;
  for (i = 0; i < n; i++) {
    uv_ip4_name(&a[i].address.address4, s, sizeof(s));
    uv_ip4_name(&a[i].netmask.netmask4, m, sizeof(m));
    printf("%s %s %s internal=%d\n", a[i].name, s, m, a[i].is_internal);
  }
  ok = ok && strcmp(a[0].name, "lo") == 0 && a[0].is_internal && strcmp(a[1].name, "eth0") == 0 && !a[1].is_internal && freed == 1;
  uv_free_interface_addresses(a, n);
  puts(ok ? "PASS" : "FAIL");
  return !ok;
}
