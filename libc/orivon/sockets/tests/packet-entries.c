// What getifaddrs tells beside the addresses, as Linux does: an AF_PACKET entry for every card, first, and the address a
// card to other computers broadcasts to. What the cards are differs, so only their shape is printed.
// host: --members
#include <ifaddrs.h>
#include <net/if.h>
#include <net/if_arp.h>
#include <netinet/in.h>
#include <netpacket/packet.h>
#include "common.h"

int main(void) {
  struct ifaddrs *list;
  RESULT(getifaddrs(&list));
  int first = 1, seen = 0, lo_packet = 0, ether_packet = 0, broadcasts = 0, lo_broadcast = 0, others = 0, without = 0;
  for (struct ifaddrs *i = list; i; i = i->ifa_next) {
    if (!i->ifa_addr) continue;
    if (i->ifa_addr->sa_family == AF_PACKET) {
      first &= !seen;
      struct sockaddr_ll *link = (struct sockaddr_ll *)i->ifa_addr;
      int whole = link->sll_ifindex == (int)if_nametoindex(i->ifa_name) && link->sll_halen == 6 && !i->ifa_netmask;
      if (i->ifa_flags & IFF_LOOPBACK) lo_packet = whole && link->sll_hatype == ARPHRD_LOOPBACK;
      else if ((i->ifa_flags & IFF_BROADCAST) && link->sll_hatype == ARPHRD_ETHER) {
        struct sockaddr_ll *all = (struct sockaddr_ll *)i->ifa_broadaddr;
        ether_packet |= whole && all && all->sll_family == AF_PACKET && all->sll_halen == 6 && all->sll_addr[0] == 0xff && all->sll_addr[5] == 0xff;
      }
      continue;
    }
    seen = 1;
    if (i->ifa_addr->sa_family != AF_INET) continue;
    if (i->ifa_flags & IFF_LOOPBACK) lo_broadcast |= !!(i->ifa_flags & IFF_BROADCAST);
    else if (i->ifa_flags & IFF_BROADCAST) {
      others++;
      struct sockaddr_in *all = (struct sockaddr_in *)i->ifa_broadaddr;
      if (all && all->sin_family == AF_INET && (ntohl(all->sin_addr.s_addr) & 0xff) == 0xff) broadcasts++;
      else without++;
    }
  }
  printf("packet entries first %d\n", first);
  printf("loopback packet entry %d\n", lo_packet);
  printf("ethernet packet entry %d\n", ether_packet);
  printf("broadcast address on the card's IPv4 %d\n", others > 0 && broadcasts > 0 && !without);
  printf("loopback broadcasts %d\n", lo_broadcast);
  freeifaddrs(list);
  return 0;
}
