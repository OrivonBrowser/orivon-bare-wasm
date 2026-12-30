// What only the superuser may do: an ordinary user is told so, and the few harmless forms work.
// build: fork
// covers: f:chroot f:mount f:umount f:umount2 f:setns f:unshare f:ioperm f:iopl f:capget f:capset f:klogctl f:sethostname f:setdomainname f:reboot
// covers: f:delete_module f:init_module f:swapon f:swapoff f:settimeofday f:acct f:adjtime f:adjtimex f:clock_adjtime f:pivot_root f:stime
#include "common.h"
#include <sched.h>
#include <sys/io.h>
#include <sys/klog.h>
#include <sys/mount.h>
#include <sys/quota.h>
#include <sys/reboot.h>
#include <sys/swap.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/timex.h>
#include <linux/capability.h>
#include <linux/reboot.h>
#include <time.h>

extern int delete_module(const char *, unsigned);
extern int init_module(void *, unsigned long, const char *);
extern int pivot_root(const char *, const char *);
extern int capget(cap_user_header_t, cap_user_data_t);
extern int capset(cap_user_header_t, const cap_user_data_t);
#ifdef __wasm__
extern int stime(const time_t *);
#else
static int stime(const time_t *t) { struct timespec s = {*t, 0}; return clock_settime(CLOCK_REALTIME, &s); }
#endif

int main(void) {
  mkdir("d", 0755);
  SAY("chroot", chroot("d"));
  SAY("chroot /", chroot("/"));
  SAY("chroot nowhere", chroot("nowhere"));
  SAY("mount", mount("none", "d", "tmpfs", 0, 0));
  SAY("mount bind", mount("d", "d", 0, MS_BIND, 0));
  SAY("umount", umount("d"));
  SAY("umount2", umount2("d", MNT_DETACH));
  SAY("umount2 bad flags", umount2("d", 0x1000));
  SAY("setns bad fd", setns(-1, 0));
  { int fd = open("d", O_RDONLY); SAY("setns a folder", setns(fd, 0)); close(fd); }
  SAY("unshare nothing", unshare(0));
  SAY("unshare mount", unshare(CLONE_NEWNS));
  SAY("unshare net", unshare(CLONE_NEWNET));
  SAY("unshare uts", unshare(CLONE_NEWUTS));
  SAY("unshare bad", unshare(0x1));
  SAY("ioperm on", ioperm(0x80, 1, 1));
  SAY("ioperm off", ioperm(0x80, 1, 0));
  SAY("ioperm past the end", ioperm(0x10000, 1, 1));
  SAY("iopl 3", iopl(3));
  SAY("iopl 0", iopl(0));
  SAY("iopl 4", iopl(4));
  { struct __user_cap_header_struct h = {_LINUX_CAPABILITY_VERSION_3, 0}; struct __user_cap_data_struct d[2]; memset(d, 0xff, sizeof d);
    SAY("capget", capget(&h, d)); printf("none held %d\n", !d[0].effective && !d[1].effective && !d[0].permitted && !d[1].permitted);
    h.version = 0; SAY("capget bad version", capget(&h, d)); printf("told the version %#x\n", h.version);
    h.version = _LINUX_CAPABILITY_VERSION_3; h.pid = 999999; SAY("capget nobody", capget(&h, d));
    h.pid = 0; memset(d, 0, sizeof d); SAY("capset empty", capset(&h, d));
    d[0].effective = d[0].permitted = 1 << CAP_SYS_ADMIN; SAY("capset admin", capset(&h, d)); }
  { SAY("klog clear", klogctl(5, 0, 0)); SAY("klog console level", klogctl(8, 0, 4)); SAY("klog bad", klogctl(99, 0, 0)); }
  SAY("sethostname", sethostname("x", 1));
  SAY("sethostname long", sethostname("x", 1000));
  SAY("setdomainname", setdomainname("x", 1));
  SAY("reboot", reboot(RB_AUTOBOOT));
  SAY("reboot halt", reboot(RB_HALT_SYSTEM));
  SAY("delete_module", delete_module("nothing", 0));
  { char image[8] = {0}; SAY("init_module", init_module(image, sizeof image, "")); }
  SAY("swapon", swapon("f", 0));
  SAY("swapoff", swapoff("f"));
  { struct timeval tv; gettimeofday(&tv, 0); time_t t = tv.tv_sec; SAY("settimeofday", settimeofday(&tv, 0)); tv.tv_usec = 2000000; SAY("settimeofday bad", settimeofday(&tv, 0)); SAY("stime", stime(&t)); }
  SAY("acct off", acct(0));
  SAY("acct on", acct("f"));
  { struct timeval d = {1, 0}, o = {7, 7}; SAY("adjtime read", adjtime(0, &o)); printf("nothing pending %d\n", !o.tv_sec && !o.tv_usec); SAY("adjtime set", adjtime(&d, 0)); SAY("adjtime nothing", adjtime(0, 0)); }
  { struct timex x; memset(&x, 0, sizeof x); int r = adjtimex(&x); printf("adjtimex read ok %d, has time %d, tick %d\n", r >= 0, x.time.tv_sec > 1000000000, x.tick > 9000 && x.tick < 11000);
    x.modes = ADJ_OFFSET; x.offset = 1; SAY("adjtimex set", adjtimex(&x)); SAY("adjtimex NULL", adjtimex(0));
    memset(&x, 0, sizeof x); r = clock_adjtime(CLOCK_REALTIME, &x); printf("clock_adjtime read ok %d\n", r >= 0);
    x.modes = ADJ_FREQUENCY; SAY("clock_adjtime set", clock_adjtime(CLOCK_REALTIME, &x));
    x.modes = 0; SAY("clock_adjtime monotonic", clock_adjtime(CLOCK_MONOTONIC, &x)); SAY("clock_adjtime bad clock", clock_adjtime(99, &x)); }
  SAY("pivot_root", pivot_root("d", "d"));
  return 0;
}
