// linux: no, the interfaces named are those the sentences of the table promise: lo and eth0
// covers: o:SIOCGIFCONF o:SIOCGIFBR
#include "common.h"
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <linux/sockios.h>
int main(void) {
  int s = socket(AF_INET, SOCK_DGRAM, 0);
  struct ifconf c = {0};
  R("size asked", ioctl(s, SIOCGIFCONF, &c)); int need = c.ifc_len; printf("need two %d\n", need == 2 * (int)sizeof(struct ifreq));
  struct ifreq r[8]; c.ifc_len = sizeof r; c.ifc_req = r; R("list", ioctl(s, SIOCGIFCONF, &c));
  int n = c.ifc_len / sizeof r[0]; printf("count %d\n", n);
  for (int i = 0; i < n; i++) { struct sockaddr_in *a = (void *)&r[i].ifr_addr; printf("%s family inet %d loopback %d\n", r[i].ifr_name, a->sin_family == AF_INET, (ntohl(a->sin_addr.s_addr) >> 24) == 127); }
  // no hardware address
  for (int i = 0; i < n; i++) { struct ifreq q = r[i]; errno = 0; int k = ioctl(s, SIOCGIFHWADDR, &q); int zero = 1; for (int j = 0; j < 6; j++) if (q.ifr_hwaddr.sa_data[j]) zero = 0; printf("hwaddr %s: %d %s zero %d\n", r[i].ifr_name, k, en(k ? errno : 0), zero); }
  c.ifc_len = sizeof r[0]; c.ifc_req = r; R("room for one", ioctl(s, SIOCGIFCONF, &c)); printf("len one %d\n", c.ifc_len == sizeof r[0]);
  c.ifc_len = 7; c.ifc_req = r; R("room for none", ioctl(s, SIOCGIFCONF, &c)); printf("len %d\n", c.ifc_len);
  c.ifc_len = sizeof r; c.ifc_req = (void *)-64; R("bad buffer", ioctl(s, SIOCGIFCONF, &c));
  R("bad struct", ioctl(s, SIOCGIFCONF, (void *)-64));
  int fd = open("reg", O_CREAT | O_RDWR, 0600); c.ifc_len = sizeof r; c.ifc_req = r; R("on a file", ioctl(fd, SIOCGIFCONF, &c)); unlink("reg");
  R("on closed", ioctl(300, SIOCGIFCONF, &c));
  long br[3] = {1, 0, 0}; R("SIOCGIFBR", ioctl(s, SIOCGIFBR, br)); R("SIOCGIFBR NULL", ioctl(s, SIOCGIFBR, 0));
  return 0;
}
