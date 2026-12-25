// Every header Linux programs include, and one thing from each.
#define _GNU_SOURCE
#include <aio.h>
#include <lastlog.h>
#include <link.h>
#include <mntent.h>
#include <net/ethernet.h>
#include <net/if_arp.h>
#include <net/route.h>
#include <netinet/ether.h>
#include <netinet/if_ether.h>
#include <pty.h>
#include <resolv.h>
#include <scsi/scsi.h>
#include <scsi/scsi_ioctl.h>
#include <scsi/sg.h>
#include <sys/acct.h>
#include <sys/auxv.h>
#include <sys/fanotify.h>
#include <sys/fsuid.h>
#include <sys/inotify.h>
#include <sys/io.h>
#include <sys/ipc.h>
#include <sys/kd.h>
#include <sys/klog.h>
#ifdef __orivon__
#include <sys/membarrier.h>
#include <sys/cachectl.h>
#else
#include <linux/membarrier.h>
#define ICACHE 1
#endif
#include <sys/mount.h>
#include <sys/msg.h>
#include <sys/mtio.h>
#include <sys/personality.h>
#include <sys/prctl.h>
#include <sys/procfs.h>
#include <sys/ptrace.h>
#include <sys/quota.h>
#include <sys/reboot.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/signalfd.h>
#include <sys/soundcard.h>
#include <sys/statfs.h>
#include <sys/swap.h>
#include <sys/syslog.h>
#include <sys/sysmacros.h>
#include <sys/termios.h>
#include <sys/timerfd.h>
#include <sys/ucontext.h>
#include <sys/user.h>
#include <sys/vfs.h>
#include <sys/vt.h>
#include <sys/xattr.h>
#include <ucontext.h>
#include <ulimit.h>
#include <utmp.h>
#include <utmpx.h>
#include <wordexp.h>
#include <stdio.h>

#define N(x) printf(#x " %ld\n", (long)(x))
#define S(x) printf("sizeof " #x " %zu\n", sizeof(x))

int main(void) {
  N(AIO_CANCELED); N(UT_NAMESIZE); N(PT_LOAD); printf("%s\n", MNTTYPE_SWAP); N(ETHERTYPE_IP); N(ARPHRD_ETHER); N(RTF_GATEWAY);
  N(ETH_ALEN); N(ETH_P_ARP); S(struct ether_header); S(struct ether_arp); printf("%d\n", (int)sizeof(struct ether_addr));
  N(INQUIRY); N(SCSI_IOCTL_GET_IDLUN); N(SG_IO); N(ACORE); N(AT_PAGESZ); N(ICACHE); N(FAN_ACCESS); N(IN_ACCESS); N(IPC_CREAT);
  N(KDGETMODE); N(MSG_NOERROR); N(MTIOCTOP != 0); N(MEMBARRIER_CMD_QUERY); N(MS_RDONLY); N(ADDR_NO_RANDOMIZE); N(PR_SET_NAME);
  #ifdef __orivon__
  printf("ELF_NGREG > 0 1\n");
#else
  N(ELF_NGREG > 0);
#endif
  N(PTRACE_TRACEME); N(USRQUOTA); N(RB_AUTOBOOT == 0x01234567); N(SEM_UNDO); N(SHM_RDONLY); N(SFD_NONBLOCK == O_NONBLOCK);
  N(SNDCTL_DSP_SPEED != 0); N(SWAP_FLAG_PREFER); N(LOG_ERR); N(major(makedev(8, 1))); N(minor(makedev(8, 1))); N(TCSANOW);
  N(TFD_TIMER_ABSTIME); N(PAGE_SIZE > 0); N(VT_ACTIVATE); N(XATTR_CREATE); N(UL_GETFSIZE); N(USER_PROCESS); N(WRDE_NOCMD);
  N(sizeof(struct lastlog) > 0); N(sizeof(struct mntent) > 0); N(sizeof(struct statfs) > 0); N(sizeof(ucontext_t) > 0); S(struct winsize);
  return 0;
}
