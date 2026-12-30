// The network cards: names and numbers agree between if_nameindex, if_nametoindex, if_indextoname, getifaddrs and the SIOCGIF calls, and
// each refuses what Linux refuses. Prints no card but lo: the others differ from machine to machine.
// limit: 200
// covers: f:if_nametoindex f:getifaddrs f:freeifaddrs f:if_indextoname f:if_freenameindex f:if_nameindex
#include <arpa/inet.h>
#include <errno.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *err(int e) {
  switch (e) { case 0: return "ok"; case ENODEV: return "ENODEV"; case ENXIO: return "ENXIO"; case EINVAL: return "EINVAL"; case EFAULT: return "EFAULT";
  case ENOTTY: return "ENOTTY"; case EBADF: return "EBADF"; case ENOTSOCK: return "ENOTSOCK"; case ENOMEM: return "ENOMEM"; case EOPNOTSUPP: return "EOPNOTSUPP"; }
  static char b[16]; snprintf(b, sizeof b, "errno%d", e); return b;
}

static void names(void) {
  struct if_nameindex *n = if_nameindex();
  printf("nameindex %d\n", n != NULL);
  if (!n) return;
  int count = 0, ok = 1, lo = 0, dup = 0;
  for (struct if_nameindex *p = n; p->if_index || p->if_name; p++) {
    count++;
    if (!p->if_name || !p->if_name[0] || strlen(p->if_name) >= IF_NAMESIZE || !p->if_index) ok = 0;
    char b[IF_NAMESIZE];
    if (if_nametoindex(p->if_name) != p->if_index) ok = 0;
    if (!if_indextoname(p->if_index, b) || strcmp(b, p->if_name)) ok = 0;
    if (!strcmp(p->if_name, "lo")) lo = p->if_index;
    for (struct if_nameindex *q = n; q < p; q++) if (q->if_index == p->if_index || !strcmp(q->if_name, p->if_name)) dup = 1;
  }
  printf("count>=1 %d ok %d lo %d dup %d\n", count >= 1, ok, lo, dup);
  if_freenameindex(n);
  printf("freed\n");
}

static void errors(void) {
  char b[IF_NAMESIZE + 4];
  memset(b, 'x', sizeof b);
  errno = 0; { unsigned v = if_nametoindex("nosuch0"); int e = errno; printf("nametoindex none %u %s\n", v, err(e)); }
  errno = 0; { unsigned v = if_nametoindex(""); int e = errno; printf("nametoindex empty %u %s\n", v, err(e)); }
  errno = 0; { unsigned v = if_nametoindex("abcdefghijklmnopqrstuvwxyz"); int e = errno; printf("nametoindex long %u %s\n", v, err(e)); }
  errno = 0; { unsigned v = if_nametoindex("lo0000000000000x"); int e = errno; printf("nametoindex 16 %u %s\n", v, err(e)); }
  errno = 0; { unsigned v = if_nametoindex("LO"); int e = errno; printf("nametoindex LO %u %s\n", v, err(e)); }
  errno = 0; { int v = if_indextoname(0, b) != NULL, e = errno; printf("indextoname 0 %d %s\n", v, err(e)); }
  errno = 0; { int v = if_indextoname(9999, b) != NULL, e = errno; printf("indextoname 9999 %d %s\n", v, err(e)); }
  errno = 0; { int v = if_indextoname(~0u, b) != NULL, e = errno; printf("indextoname max %d %s\n", v, err(e)); }
  errno = 0; char *r = if_indextoname(1, b); printf("indextoname 1 %d %s rest %c\n", r == b, r ? r : "-", b[IF_NAMESIZE]);
}

static const char *kind(const struct sockaddr *a) {
  if (!a) return "none";
  return a->sa_family == AF_INET ? "inet" : a->sa_family == AF_INET6 ? "inet6" : a->sa_family == AF_PACKET ? "packet" : "other";
}

static void addrs(void) {
  struct ifaddrs *a = NULL;
  printf("getifaddrs %d\n", getifaddrs(&a));
  int lo4 = 0, lopacket = 0, bad = 0, total = 0;
  for (struct ifaddrs *p = a; p; p = p->ifa_next) {
    total++;
    if (!p->ifa_name || !if_nametoindex(p->ifa_name)) bad++;
    if (p->ifa_addr && p->ifa_addr->sa_family == AF_INET && p->ifa_netmask && p->ifa_netmask->sa_family != AF_INET) bad++;
    if (p->ifa_addr && p->ifa_addr->sa_family == AF_INET6 && p->ifa_netmask && p->ifa_netmask->sa_family != AF_INET6) bad++;
    if (p->ifa_name && !strcmp(p->ifa_name, "lo") && !(p->ifa_addr && p->ifa_addr->sa_family == AF_INET6)) {
      char s[64] = "", m[64] = "";
      printf("lo %s flags up %d loopback %d running %d broadcast %d", kind(p->ifa_addr), !!(p->ifa_flags & IFF_UP), !!(p->ifa_flags & IFF_LOOPBACK),
        !!(p->ifa_flags & IFF_RUNNING), !!(p->ifa_flags & IFF_BROADCAST));
      if (p->ifa_addr && p->ifa_addr->sa_family == AF_INET) {
        lo4 = 1;
        inet_ntop(AF_INET, &((struct sockaddr_in *)p->ifa_addr)->sin_addr, s, sizeof s);
        if (p->ifa_netmask) inet_ntop(AF_INET, &((struct sockaddr_in *)p->ifa_netmask)->sin_addr, m, sizeof m);
        printf(" %s/%s", s, m);
      } else if (p->ifa_addr && p->ifa_addr->sa_family == AF_PACKET) lopacket = 1;
      printf("\n");
    }
  }
  printf("lo4 %d lopacket %d bad %d total>=2 %d\n", lo4, lopacket, bad, total >= 2);
  freeifaddrs(a);
  freeifaddrs(NULL);
  printf("freed\n");
  errno = 0;
  for (int i = 0; i < 500; i++) { if (getifaddrs(&a)) break; freeifaddrs(a); }
  printf("500 %s\n", err(errno));
}

static void req(int s, unsigned long cmd, const char *cn, const char *name) {
  struct ifreq r;
  memset(&r, 0, sizeof r);
  strncpy(r.ifr_name, name, IFNAMSIZ - 1);
  errno = 0;
  if (ioctl(s, cmd, &r)) { printf("%s %s %s\n", cn, name, err(errno)); return; }
  if (cmd == SIOCGIFADDR || cmd == SIOCGIFNETMASK || cmd == SIOCGIFBRDADDR || cmd == SIOCGIFDSTADDR) {
    char b[64]; inet_ntop(AF_INET, &((struct sockaddr_in *)&r.ifr_addr)->sin_addr, b, sizeof b);
    printf("%s %s %s\n", cn, name, b);
  } else if (cmd == SIOCGIFFLAGS) printf("%s %s up %d loop %d running %d\n", cn, name, !!(r.ifr_flags & IFF_UP), !!(r.ifr_flags & IFF_LOOPBACK), !!(r.ifr_flags & IFF_RUNNING));
  else if (cmd == SIOCGIFINDEX) printf("%s %s %d\n", cn, name, r.ifr_ifindex);
  else if (cmd == SIOCGIFHWADDR) printf("%s %s fam %d zero %d\n", cn, name, r.ifr_hwaddr.sa_family, !memcmp(r.ifr_hwaddr.sa_data, "\0\0\0\0\0\0", 6));
  else printf("%s %s %d\n", cn, name, r.ifr_mtu);
}

static void ioctls(void) {
  int s = socket(AF_INET, SOCK_DGRAM, 0);
#define R(c, n) req(s, c, #c, n)
  R(SIOCGIFINDEX, "lo"); R(SIOCGIFFLAGS, "lo"); R(SIOCGIFADDR, "lo"); R(SIOCGIFNETMASK, "lo"); R(SIOCGIFMTU, "lo"); R(SIOCGIFHWADDR, "lo");
  R(SIOCGIFBRDADDR, "lo"); R(SIOCGIFDSTADDR, "lo");
  R(SIOCGIFINDEX, "nosuch0"); R(SIOCGIFFLAGS, "nosuch0"); R(SIOCGIFADDR, "nosuch0"); R(SIOCGIFHWADDR, "nosuch0");
  struct ifreq r;
  memset(&r, 0, sizeof r); r.ifr_ifindex = 1;
  int g = ioctl(s, SIOCGIFNAME, &r); printf("SIOCGIFNAME 1 %d %s\n", g, r.ifr_name);
  memset(&r, 0, sizeof r); r.ifr_ifindex = 9999; errno = 0;
  int n = ioctl(s, SIOCGIFNAME, &r); printf("SIOCGIFNAME 9999 %d %s\n", n, err(errno));
  struct ifconf c = {0};
  n = ioctl(s, SIOCGIFCONF, &c); printf("IFCONF null %d size>0 %d mult %d\n", n, c.ifc_len > 0, (int)(c.ifc_len % sizeof(struct ifreq)));
  struct ifreq arr[32];
  c.ifc_len = sizeof arr; c.ifc_req = arr;
  n = ioctl(s, SIOCGIFCONF, &c);
  int lo = 0;
  for (unsigned i = 0; i < c.ifc_len / sizeof *arr; i++) if (!strcmp(arr[i].ifr_name, "lo")) lo = 1;
  printf("IFCONF %d lo %d\n", n, lo);
  c.ifc_len = 0; n = ioctl(s, SIOCGIFCONF, &c); printf("IFCONF 0 %d len %d\n", n, c.ifc_len);
  c.ifc_len = sizeof *arr; n = ioctl(s, SIOCGIFCONF, &c); printf("IFCONF one %d len %d\n", n, (int)(c.ifc_len / sizeof *arr));
  errno = 0; n = ioctl(s, SIOCGIFADDR, NULL); printf("null %d %s\n", n, err(errno));
  errno = 0; n = ioctl(1000, SIOCGIFFLAGS, &r); printf("badfd %d %s\n", n, err(errno));
  int p[2]; if (pipe(p)) return;
  strcpy(r.ifr_name, "lo"); errno = 0; n = ioctl(p[0], SIOCGIFFLAGS, &r); printf("pipe %d %s\n", n, err(errno));
  int t = socket(AF_UNIX, SOCK_STREAM, 0);
  req(t, SIOCGIFFLAGS, "unix", "lo");
  req(t, SIOCGIFADDR, "unix", "lo");
  req(t, SIOCGIFNETMASK, "unix", "lo");
  t = socket(AF_INET6, SOCK_STREAM, 0);
  req(t, SIOCGIFINDEX, "tcp6", "lo");
  req(t, SIOCGIFADDR, "tcp6", "lo");
  req(t, SIOCGIFNETMASK, "tcp6", "lo");
  req(t, SIOCGIFDSTADDR, "tcp6", "lo");
  req(t, SIOCGIFMTU, "tcp6", "lo");
}

static void *thr(void *a) { names(); return a; }

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  names(); errors(); addrs(); ioctls();
  pthread_t t[2];
  struct if_nameindex *n = if_nameindex();
  printf("twice %d\n", n != NULL);
  pthread_create(&t[0], NULL, thr, NULL); pthread_join(t[0], NULL);
  if_freenameindex(n);
  return 0;
}
