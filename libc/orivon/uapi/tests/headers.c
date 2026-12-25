// The kernel's headers, which programs include for constants and structures, together with the C library's own.
#include <arpa/inet.h>
#include <net/if.h>
#include <net/if_arp.h>
#include <netinet/if_ether.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/bitypes.h>
#include <sys/pidfd.h>
#include <sys/socket.h>
#include <unistd.h>
#include <linux/blkpg.h>
#include <linux/capability.h>
#include <linux/cdrom.h>
#include <linux/ethtool.h>
#include <linux/fb.h>
#include <linux/fd.h>
#include <linux/fiemap.h>
#include <linux/filter.h>
#include <linux/hdreg.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <linux/if_addr.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <linux/if_tun.h>
#include <linux/if_vlan.h>
#include <linux/input.h>
#include <linux/joystick.h>
#include <linux/loop.h>
#include <linux/major.h>
#include <linux/netfilter.h>
#include <linux/netfilter_ipv4.h>
#include <linux/netfilter_ipv6.h>
#include <linux/mii.h>
#include <linux/random.h>
#include <linux/rfkill.h>
#include <linux/rtc.h>
#include <linux/sched.h>
#include <linux/seccomp.h>
#include <linux/serial.h>
#include <linux/sock_diag.h>
#include <linux/tls.h>
#include <linux/watchdog.h>
#include <linux/auxvec.h>
#include <linux/can.h>
#include <linux/can/bcm.h>
#include <linux/can/j1939.h>
#include <linux/can/raw.h>
#include <linux/dma-buf.h>
#include <linux/hidraw.h>
#include <linux/joystick.h>
#include <linux/keyboard.h>
#include <linux/memfd.h>
#include <linux/netfilter_ipv4.h>
#include <linux/netfilter_ipv6.h>
#include <linux/perf_event.h>
#include <linux/qrtr.h>
#include <linux/string.h>
#include <linux/taskstats.h>
#include <linux/tipc.h>
#include <linux/tls.h>
#include <linux/userfaultfd.h>
#include <linux/videodev2.h>
#include <linux/vm_sockets.h>
#include <linux/wait.h>
#include <linux/xattr.h>
#include <mtd/mtd-user.h>
#include <mtd/ubi-user.h>

#define SHOW(x) printf("%s %lx\n", #x, (unsigned long)(x))

int main(void) {
  // sys/pidfd.h: nothing is printed when the calls work.
  int self = pidfd_open(getpid(), 0);
  if (self < 0 || pidfd_send_signal(self, 0, 0, 0) != 0 || pidfd_getfd(self, 1, 0) < 0) return 1;
  SHOW(LOOP_SET_FD); SHOW(HDIO_GETGEO); SHOW(I2C_SLAVE); SHOW(TUNSETIFF); SHOW(ETH_P_IP); SHOW(ETH_ALEN);
  SHOW(BPF_LD | BPF_H | BPF_ABS); SHOW(SO_ATTACH_FILTER != 0); SHOW(CAP_SYS_ADMIN); SHOW(_LINUX_CAPABILITY_VERSION_3);
  SHOW(KEY_A); SHOW(EV_KEY); SHOW(FBIOGET_VSCREENINFO); SHOW(FDGETPRM != 0); SHOW(CDROMEJECT); SHOW(BLKPG);
  SHOW(RFKILL_TYPE_WLAN); SHOW(WDIOC_KEEPALIVE); SHOW(MEMERASE); SHOW(ARPHRD_ETHER); SHOW(IFF_UP); SHOW(RNDGETENTCNT);
  SHOW(TLS_TX); SHOW(TLS_1_3_VERSION); SHOW(sizeof(struct tls12_crypto_info_aes_gcm_128));
  SHOW(SO_ORIGINAL_DST); SHOW(NF_ACCEPT); SHOW(sizeof(union nf_inet_addr));
  struct loop_info64 l; struct hd_driveid h; struct ethhdr e; struct sock_filter f = BPF_STMT(BPF_RET | BPF_K, 4);
  struct input_id id; struct __user_cap_header_struct c;
  printf("sizes %d %d %d %d %d %d %d\n", (int)sizeof l, (int)sizeof h, (int)sizeof e, (int)sizeof f, (int)sizeof id, (int)sizeof c,
         (int)sizeof(struct ethtool_cmd));
  return 0;
}
