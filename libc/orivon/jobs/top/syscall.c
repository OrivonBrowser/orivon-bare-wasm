// syscall(2). A program names a call by Linux's number and passes what that call takes, so what each number takes is
// written down: the library's own function is called where it has one, the host is handed the number where the library
// adds nothing to it, and any other number answers as Linux would an ordinary user.
#define _GNU_SOURCE
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include "syscall.h"
#include "syscall_table.h"
#undef syscall

// What the host answers itself, with its arguments: i an int, u a pointer, size_t or unsigned, l 64 bits. An empty
// string is a call it refuses whatever it is given.
static const char *shape(long number) {
  switch (number) {
    case SYS_nfsservctl: case SYS_vhangup: case SYS_init_module: case SYS_delete_module: case SYS_syslog:
    case SYS_reboot: case SYS_sethostname: case SYS_setdomainname: case SYS_sync: case SYS_sched_yield:
    case SYS_fanotify_init: case SYS_fanotify_mark: case SYS_bpf: case SYS_rseq:
      return "";
    case SYS_timer_getoverrun: case SYS_timer_delete: case SYS_umask: case SYS_personality: case SYS_unshare:
    case SYS_setfsuid: case SYS_setfsgid: case SYS_syncfs: case SYS_sched_get_priority_max:
    case SYS_sched_get_priority_min: case SYS_sched_getscheduler:
      return "i";
    case SYS_chroot: case SYS_acct: case SYS_times: case SYS_adjtimex: case SYS_sysinfo: case SYS_mq_unlink:
    case SYS_inotify_init1: case SYS_swapoff:
      return "u";
    case SYS_ioprio_get: case SYS_getpriority: case SYS_msgget: case SYS_setns: case SYS_inotify_rm_watch:
    case SYS_timerfd_create:
      return "ii";
    case SYS_umount2: case SYS_swapon:
      return "ui";
    case SYS_getitimer: case SYS_timer_gettime: case SYS_sched_getparam: case SYS_sched_setparam:
    case SYS_sched_rr_get_interval: case SYS_getrlimit: case SYS_setrlimit: case SYS_getrusage: case SYS_mq_notify:
    case SYS_timerfd_gettime: case SYS_clock_adjtime: case SYS_membarrier: case SYS_pidfd_open:
      return "iu";
    case SYS_pivot_root: case SYS_capget: case SYS_capset: case SYS_set_robust_list: case SYS_settimeofday:
    case SYS_memfd_create:
      return "uu";
    case SYS_ioprio_set: case SYS_setpriority: case SYS_semget:
      return "iii";
    case SYS_close_range: case SYS_seccomp:
      return "uuu";
    case SYS_inotify_add_watch:
      return "iuu";
    case SYS_sched_setattr:
      return "iuu";
    case SYS_sched_getattr:
      return "iuuu";
    case SYS_setitimer: case SYS_timer_create: case SYS_sched_setaffinity:
    case SYS_sched_getaffinity: case SYS_mq_getsetattr: case SYS_semop:
      return "iuu";
    case SYS_msgctl: case SYS_shmctl: case SYS_sched_setscheduler: case SYS_rt_sigqueueinfo:
      return "iiu";
    case SYS_shmget: case SYS_open_by_handle_at:
      return "iui";
    case SYS_signalfd4:
      return "iuui";
    case SYS_semctl: case SYS_rt_tgsigqueueinfo:
      return "iiiu";
    case SYS_ptrace: case SYS_timer_settime: case SYS_timerfd_settime: case SYS_prlimit64: case SYS_pidfd_send_signal: case SYS_tee:
      return "iiuu";
    case SYS_vmsplice: case SYS_msgsnd:
      return "iuui";
    case SYS_semtimedop:
      return "iuuu";
    case SYS_kcmp:
      return "iiiuu";
    case SYS_quotactl:
      return "iuiu";
    case SYS_mount:
      return "uuuuu";
    case SYS_mq_open:
      return "uiuu";
    case SYS_mq_timedsend: case SYS_mq_timedreceive: case SYS_prctl:
      return "iuuuu";
    case SYS_msgrcv:
      return "iuuii";
    case SYS_name_to_handle_at:
      return "iuuui";
    case SYS_statx:
      return "iuiuu";
    case SYS_readahead:
      return "ilu";
    case SYS_sync_file_range:
      return "illu";
    case SYS_splice: case SYS_copy_file_range:
      return "iuiuuu";
    case SYS_process_vm_readv: case SYS_process_vm_writev:
      return "iuuuuu";
  }
  return 0;
}

static long pass(long number, const char *types, va_list *ap) {
  long long word[6] = { 0 };
  for (int i = 0; types[i]; i++)
    word[i] = types[i] == 'l' ? NEXT(long long) : types[i] == 'i' ? (long long)NEXT(int) : (long long)NEXT(unsigned);
  // statx answers a file's type: in this library's numbers, which the host is told after the last argument.
  if (number == SYS_statx) word[5] = 1;  // __ORIVON_LINUX_TYPES, orivon_syscall.h
  return __syscall_ret(__orivon_raw(number, word[0], word[1], word[2], word[3], word[4], word[5]));
}

// What neither the library nor the host has, and Linux refuses an ordinary user with something other than ENOSYS.
static int refusal(long number) {
  switch (number) {
    case SYS_kexec_load: case SYS_kexec_file_load: case SYS_finit_module: case SYS_userfaultfd: case SYS_open_tree:
    case SYS_move_mount: case SYS_fsopen: case SYS_fsconfig: case SYS_fsmount: case SYS_fspick: case SYS_lookup_dcookie:
      return EPERM;
    case SYS_perf_event_open:
      return EACCES;
  }
  return 0;
}

// A 32-bit kernel numbers a second form of each call that carries a time, for a 64-bit one. A time is 64 bits in every call
// here, so a program that asks by the second number is asking the first.
static long plain(long number) {
  static const short first[] = {
    SYS_clock_gettime, SYS_clock_settime, SYS_clock_adjtime, SYS_clock_getres, SYS_clock_nanosleep, SYS_timer_gettime,
    SYS_timer_settime, SYS_timerfd_gettime, SYS_timerfd_settime, SYS_utimensat, SYS_pselect6, SYS_ppoll, 0,
    SYS_io_pgetevents, SYS_recvmmsg, SYS_mq_timedsend, SYS_mq_timedreceive, SYS_semtimedop, SYS_rt_sigtimedwait,
    SYS_futex, SYS_sched_rr_get_interval,
  };
  if (number < 403 || number > 423 || !first[number - 403]) return number;
  return first[number - 403];
}

void __orivon_limits_changed(void);

hidden long __orivon_syscall_list(long number, va_list *ap) {
  static int (*const parts[])(long, va_list *, long *) = {
    __orivon_sys_files, __orivon_sys_paths, __orivon_sys_process,
    __orivon_sys_signals, __orivon_sys_memory, __orivon_sys_sockets,
  };
  long result = -1;
  const char *types;
  number = plain(number);
  if (__orivon_sys_bad(number, ap)) {
    errno = EFAULT;
  } else if (number == SYS_futex) {
    result = __orivon_sys_futex(ap);
  } else if ((types = shape(number))) {
    result = pass(number, types, ap);
  } else {
    unsigned i = 0;
    while (i < sizeof parts / sizeof *parts && !parts[i](number, ap, &result)) i++;
    if (i == sizeof parts / sizeof *parts) {
      int refused = refusal(number);
      // The host says once which number nothing answers. Numbers past Linux's are not for a program to reach.
      if (refused) errno = refused;
      else if (number >= 0 && number < 1000) result = __syscall_ret(__orivon_raw(number, 0, 0, 0, 0, 0, 0));
      else errno = ENOSYS;
    }
  }
  // The bound on memory the allocators hold is read again.
  if (number == SYS_setrlimit || number == SYS_prlimit64) __orivon_limits_changed();
  return result;
}

long syscall(long number, ...) {
  va_list list;
  va_start(list, number);
  long result = __orivon_syscall_list(number, &list);
  va_end(list);
  return result;
}
