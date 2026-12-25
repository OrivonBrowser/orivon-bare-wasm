// Every netlink protocol Linux numbers has its name, as programs that list them expect, and one the kernel lacks is refused.
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <linux/netlink.h>

int main(void) {
	printf("%d %d %d %d %d %d\n", NETLINK_ROUTE, NETLINK_USERSOCK, NETLINK_FIREWALL, NETLINK_IP6_FW, NETLINK_CRYPTO, NETLINK_INET_DIAG);
	printf("%d %d %d\n", NETLINK_ADD_MEMBERSHIP, NETLINK_PKTINFO, NETLINK_EXT_ACK);
	int fd = socket(AF_NETLINK, SOCK_RAW, 30);
	printf("unknown protocol: %d %s\n", fd, errno == EPROTONOSUPPORT ? "EPROTONOSUPPORT" : "other");
	return 0;
}
