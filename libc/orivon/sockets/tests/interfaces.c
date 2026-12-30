// The interfaces as ioctl and getifaddrs tell them. Every computer has lo; what else it has differs.
// covers: f:if_indextoname f:if_nametoindex f:inet_ntoa
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <linux/sockios.h>
#include <sys/ioctl.h>
#include "common.h"

int main(void) {
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  struct ifreq r;
  memset(&r, 0, sizeof r);
  strcpy(r.ifr_name, "lo");
  RESULT(ioctl(fd, SIOCGIFINDEX, &r));
  printf("index %d\n", r.ifr_ifindex);
  RESULT(ioctl(fd, SIOCGIFFLAGS, &r));
  printf("up %d loopback %d running %d\n", !!(r.ifr_flags & IFF_UP), !!(r.ifr_flags & IFF_LOOPBACK), !!(r.ifr_flags & IFF_RUNNING));
  RESULT(ioctl(fd, SIOCGIFADDR, &r));
  printf("address %s family %d\n", inet_ntoa(((struct sockaddr_in *)&r.ifr_addr)->sin_addr), r.ifr_addr.sa_family == AF_INET);
  RESULT(ioctl(fd, SIOCGIFNETMASK, &r));
  printf("netmask %s\n", inet_ntoa(((struct sockaddr_in *)&r.ifr_netmask)->sin_addr));
  RESULT(ioctl(fd, SIOCGIFMTU, &r));
  printf("mtu %d\n", r.ifr_mtu);
  RESULT(ioctl(fd, SIOCGIFHWADDR, &r));
  printf("loopback hardware %d %d\n", r.ifr_hwaddr.sa_family, r.ifr_hwaddr.sa_data[0]);
  memset(&r, 0, sizeof r);
  r.ifr_ifindex = 1;
  RESULT(ioctl(fd, SIOCGIFNAME, &r));
  printf("name %s\n", r.ifr_name);
  strcpy(r.ifr_name, "nothing0");
  RESULT(ioctl(fd, SIOCGIFINDEX, &r));
  struct ifreq table[16];
  struct ifconf conf;
  conf.ifc_len = sizeof table;
  conf.ifc_req = table;
  RESULT(ioctl(fd, SIOCGIFCONF, &conf));
  int lo = 0;
  for (unsigned i = 0; i < conf.ifc_len / sizeof *table; i++) lo |= !strcmp(table[i].ifr_name, "lo");
  printf("conf lists lo %d, whole records %d\n", lo, conf.ifc_len % (int)sizeof *table == 0);
  conf.ifc_buf = 0;
  RESULT(ioctl(fd, SIOCGIFCONF, &conf));
  printf("size needed %d\n", conf.ifc_len > 0);
  int n = -1;
  RESULT(ioctl(fd, SIOCOUTQ, &n));
  printf("unsent %d\n", n);
  RESULT(ioctl(fd, SIOCATMARK, &n) < 0);
  RESULT(ioctl(1000, SIOCGIFFLAGS, &r));
  int pipes[2];
  pipe(pipes);
  RESULT(ioctl(pipes[0], SIOCGIFFLAGS, &r));
  printf("if_nametoindex %u %u\n", if_nametoindex("lo"), if_nametoindex("nothing0"));
  char name[IF_NAMESIZE] = "";
  printf("if_indextoname %s\n", if_indextoname(1, name) ? name : err());
  struct if_nameindex *all = if_nameindex();
  printf("nameindex first %u %s\n", all[0].if_index, all[0].if_name);
  if_freenameindex(all);
  struct ifaddrs *list;
  RESULT(getifaddrs(&list));
  int v4 = 0;
  for (struct ifaddrs *i = list; i; i = i->ifa_next)
    if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !strcmp(i->ifa_name, "lo"))
      v4 = ((struct sockaddr_in *)i->ifa_netmask)->sin_addr.s_addr == htonl(0xff000000) && (i->ifa_flags & IFF_LOOPBACK) && (i->ifa_flags & IFF_UP);
  printf("getifaddrs lo %d\n", v4);
  freeifaddrs(list);
  return 0;
}
