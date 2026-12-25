// The calls that change the computer, or look into another program, each as an ordinary user makes it.
#define _GNU_SOURCE
#include <fcntl.h>
#include <grp.h>
#include <sched.h>
#include <signal.h>
#include <string.h>
#include <sys/acct.h>
#include <sys/fsuid.h>
#include <sys/io.h>
#include <sys/klog.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/personality.h>
#include <sys/ptrace.h>
#include <sys/quota.h>
#include <sys/reboot.h>
#include <sys/swap.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/timex.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "say.h"

static int child(void *arg) { return *(int *)arg; }

int main(void) {
  SAY("chroot", chroot("/"));
  SAY("mount", mount("none", "/nowhere", "tmpfs", 0, 0));
  SAY("umount", umount("/nowhere"));
  SAY("umount2", umount2("/", 0));
  SAY("setns", setns(0, 0));
  SAY("unshare of nothing", unshare(0));
  SAY("unshare of mounts", unshare(CLONE_NEWNS));
  SAY("ioperm", ioperm(0x80, 1, 1));
  SAY("iopl", iopl(3));
  SAY("klogctl clear", klogctl(5, 0, 0));
  SAY("sethostname", sethostname("x", 1));
  SAY("setdomainname", setdomainname("x", 1));
  SAY("reboot", reboot(RB_AUTOBOOT));
  SAY("init_module", syscall(SYS_init_module, "", 0, ""));
  SAY("delete_module", syscall(SYS_delete_module, "no_such_module", 0));
  SAY("swapon", swapon("/nowhere", 0));
  SAY("swapoff", swapoff("/nowhere"));
  printf("quotactl fails %d\n", quotactl(QCMD(Q_QUOTAON, USRQUOTA), "/nowhere", 2, "/nowhere") < 0);
  struct timeval now;
  gettimeofday(&now, 0);
  SAY("settimeofday", settimeofday(&now, 0));
  struct timeval delta = { 0, 1000 }, left;
  SAY("adjtime reads", adjtime(0, &left));
  SAY("adjtime sets", adjtime(&delta, 0));
  struct timex tx = { 0 };
  SAY("adjtimex reads", adjtimex(&tx));
  memset(&tx, 0, sizeof tx);
  SAY("clock_adjtime reads", clock_adjtime(CLOCK_REALTIME, &tx));
  SAY("acct", acct("/nowhere"));
  printf("pivot_root fails %d\n", syscall(SYS_pivot_root, "/nowhere", "/nowhere") < 0);
  uid_t uid = getuid();
  SAY("setfsuid of oneself", setfsuid(uid) == (int)uid ? 0 : -1);
  SAY("setfsgid of oneself", setfsgid(getgid()) == (int)getgid() ? 0 : -1);
  SAY("setfsuid of another leaves it", (setfsuid(0), setfsuid(-1) == (int)uid ? 0 : -1));
  SAY("personality asked", personality(0xffffffff) >= 0 ? 0 : -1);
  SAY("personality set to plain", personality(0) >= 0 ? 0 : -1);
  printf("ptrace of nobody fails %d\n", ptrace(PTRACE_ATTACH, 1 << 30, 0, 0) < 0);
  char from[4] = "abc", to[4] = "";
  struct iovec local = { to, 4 }, remote = { from, 4 };
  SAY("process_vm_readv of itself", process_vm_readv(getpid(), &local, 1, &remote, 1, 0));
  printf("it read %s\n", to);
  SAY("process_vm_writev of itself", process_vm_writev(getpid(), &local, 1, &remote, 1, 0));
  printf("process_vm_readv of nobody fails %d\n", process_vm_readv(1 << 30, &local, 1, &remote, 1, 0) < 0);
  return 0;
}
