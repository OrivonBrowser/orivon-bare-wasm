// The headers of this area compile together, and their constants and structures are Linux's.
#include <mntent.h>
#include <resolv.h>
#include <wordexp.h>
#include <ulimit.h>
#include <utmp.h>
#include <utmpx.h>
#include <lastlog.h>
#include <sys/syslog.h>
#include <sys/sysmacros.h>
#include <sys/termios.h>
#include <sys/kd.h>
#include <sys/vt.h>
#include <sys/mtio.h>
#include <sys/soundcard.h>
#include <sys/user.h>
#include <sys/procfs.h>
#include <sys/cdefs.h>
#include <sys/queue.h>
#include <netinet/ether.h>
#include <scsi/scsi.h>
#include <scsi/sg.h>
#include <linux/limits.h>
#include <linux/types.h>
#include <asm/types.h>
#include <linux/version.h>
#include <linux/fs.h>
#include <linux/if.h>
#include <linux/if_link.h>
#include <linux/rtnetlink.h>
#include <linux/netlink.h>
#include <linux/sockios.h>
#include <linux/tcp.h>
#include <linux/errqueue.h>
#include <linux/futex.h>
#include <linux/random.h>
#include <linux/magic.h>
#include <endian.h>
#include <byteswap.h>
#include <error.h>
#include <argp.h>
#include <execinfo.h>
#include <obstack.h>
#include <fts.h>
#include <stdio.h>

#define V(x) printf(#x " %llx\n", (unsigned long long)(x))

int main(void)
{
	V(NAME_MAX); V(PATH_MAX); V(sizeof(__u64)); V(KERNEL_VERSION(5, 10, 3));
	V(BLKGETSIZE); V(BLKSSZGET); V(FICLONE); V(FS_IMMUTABLE_FL); V(FS_UNRM_FL); V(FS_COMPR_FL); V(FS_DIRSYNC_FL); V(FS_EXTENT_FL); V(IF_OPER_UP); V(IFF_UP);
	V(IFLA_STATS); V(IFLA_LINKINFO); V(sizeof(struct rtnl_link_stats)); V(sizeof(struct rtnl_link_stats64));
	V(RTM_GETLINK); V(RTM_GETADDR); V(RTM_GETROUTE); V(RTA_GATEWAY); V(sizeof(struct rtmsg)); V(sizeof(struct ifinfomsg));
	V(NLM_F_DUMP); V(NLMSG_HDRLEN); V(sizeof(struct nlmsghdr)); V(sizeof(struct sockaddr_nl));
	V(sizeof(struct sock_extended_err)); V(FUTEX_WAIT_BITSET); V(FUTEX_PRIVATE_FLAG);
	V(RNDGETENTCNT); V(RNDADDENTROPY); V(RNDZAPENTCNT); V(TMPFS_MAGIC); V(EXT4_SUPER_MAGIC); V(PROC_SUPER_MAGIC);
	V(AFS_SUPER_MAGIC); V(CODA_SUPER_MAGIC); V(NCP_SUPER_MAGIC); V(USBDEVICE_SUPER_MAGIC);
	V(bswap_32(0x01020304)); V(htobe16(0x0102)); V(makedev(8, 1)); V(major(makedev(8, 1))); V(LOG_ERR | LOG_DAEMON);
	V(ARGP_KEY_END); V(sizeof(struct ether_addr));

	LIST_HEAD(head, item) list = LIST_HEAD_INITIALIZER(list);
	struct item { int v; LIST_ENTRY(item) link; } a = { 1 }, b = { 2 };
	LIST_INSERT_HEAD(&list, &a, link);
	LIST_INSERT_HEAD(&list, &b, link);
	for (struct item *i = LIST_FIRST(&list); i; i = LIST_NEXT(i, link)) printf("item %d\n", i->v);
	return 0;
}
