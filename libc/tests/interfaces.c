// getifaddrs and the if_ name calls, over the host's address list, which always holds the loopback addresses.
#include <errno.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include "check.h"

int main(void)
{
	struct ifaddrs *list = 0;
	char name[IF_NAMESIZE];
	CHECK(getifaddrs(&list) == 0 && list, "the host lists addresses");
	int loop4 = 0, loop6 = 0;
	for (struct ifaddrs *i = list; i; i = i->ifa_next) {
		if (i->ifa_addr && i->ifa_addr->sa_family == AF_PACKET) {
			CHECK(!i->ifa_netmask && if_nametoindex(i->ifa_name) > 0, "a card's packet entry, with no mask");
			continue;
		}
		CHECK(i->ifa_addr && i->ifa_netmask && (i->ifa_addr->sa_family == AF_INET || i->ifa_addr->sa_family == AF_INET6), "an address with its mask");
		unsigned index = if_nametoindex(i->ifa_name);
		CHECK(index > 0 && if_indextoname(index, name) && strcmp(name, i->ifa_name) == 0, "its name and index agree");
		if (!(i->ifa_flags & IFF_LOOPBACK)) continue;
		CHECK(strcmp(i->ifa_name, "lo") == 0 && (i->ifa_flags & IFF_UP), "loopback is lo, and up");
		if (i->ifa_addr->sa_family == AF_INET) {
			loop4 = ((struct sockaddr_in *)i->ifa_addr)->sin_addr.s_addr == htonl(INADDR_LOOPBACK)
				&& ((struct sockaddr_in *)i->ifa_netmask)->sin_addr.s_addr == htonl(0xff000000);
		} else {
			loop6 = IN6_IS_ADDR_LOOPBACK(&((struct sockaddr_in6 *)i->ifa_addr)->sin6_addr)
				&& ((struct sockaddr_in6 *)i->ifa_netmask)->sin6_addr.s6_addr[15] == 0xff;
		}
	}
	CHECK(loop4, "127.0.0.1/8");
	CHECK(loop6, "::1/128");
	struct if_nameindex *names = if_nameindex();
	CHECK(names && names[0].if_index && names[0].if_name, "if_nameindex");
	if_freenameindex(names);
	CHECK(if_nametoindex("not-there") == 0 && errno == ENODEV, "no such name");
	CHECK(if_indextoname(1000, name) == 0 && errno == ENXIO, "no such index");
	freeifaddrs(list);
	DONE();
}
