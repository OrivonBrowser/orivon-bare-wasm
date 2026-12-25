// The kernel headers a program takes beside the C library's own, and a few of their numbers.
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/prctl.h>
#include <linux/prctl.h>
#include <linux/can.h>
#include <linux/fuse.h>
#include <linux/l2tp.h>
#include <linux/netfilter.h>
#include <linux/netfilter_ipv4.h>
#include <linux/nl80211.h>
#include <linux/ptrace.h>
#include <linux/taskstats.h>
#include <linux/virtio_config.h>
#include <linux/virtio_ids.h>
#include <linux/virtio_net.h>
#include <stdio.h>

int main(void) {
	struct prctl_mm_map map = { 0 };
	struct can_frame frame = { 0 };
	struct fuse_in_header header = { 0 };
	printf("prctl %d %d %d\n", PR_SET_NAME, PR_SET_NO_NEW_PRIVS, (int)(sizeof map.exe_fd));
	printf("can %d %d\n", (int)sizeof frame, CAN_MAX_DLEN);
	printf("fuse %d %d\n", (int)sizeof header, FUSE_KERNEL_VERSION);
	printf("netfilter %d %d\n", NF_ACCEPT, NF_IP_PRE_ROUTING);
	printf("nl80211 %s %d\n", NL80211_GENL_NAME, NL80211_CMD_GET_WIPHY);
	printf("virtio %d %d %d\n", VIRTIO_ID_NET, VIRTIO_F_VERSION_1, (int)sizeof(struct virtio_net_config) > 0);
	printf("others %d %d %d\n", L2TP_ATTR_CONN_ID > 0, PTRACE_O_TRACESYSGOOD, TASKSTATS_CMD_GET);
	return 0;
}
