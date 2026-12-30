// syscall(2)'s calls that the library's own functions answer read and write the program's memory themselves, so what a
// number is handed is looked at first: an address that is not the program's is EFAULT, as from Linux's kernel, and not a
// trap. The calls the host answers are looked at there.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/syscall.h>
#include <orivon_address.h>
#include "syscall_table.h"

enum kind {
  TEXT,      // a string
  MAY_TEXT,  // a string, or none
  ROOM,      // that many bytes
  MAY,       // that many bytes, or none
  LIST,      // a list of strings ended by none, or no list
};

struct taken { short number; unsigned char place, kind; unsigned short bytes; };

static const struct taken table[] = {
  { SYS_openat, 1, TEXT, 0 }, { SYS_openat2, 1, TEXT, 0 }, { SYS_openat2, 2, ROOM, 24 },
  { SYS_mknodat, 1, TEXT, 0 }, { SYS_mkdirat, 1, TEXT, 0 }, { SYS_unlinkat, 1, TEXT, 0 }, { SYS_faccessat, 1, TEXT, 0 },
  { SYS_faccessat2, 1, TEXT, 0 }, { SYS_fchmodat, 1, TEXT, 0 }, { SYS_fchmodat2, 1, TEXT, 0 }, { SYS_fchownat, 1, TEXT, 0 },
  { SYS_readlinkat, 1, TEXT, 0 }, { SYS_newfstatat, 1, TEXT, 0 }, { SYS_utimensat, 1, MAY_TEXT, 0 }, { SYS_utimensat, 2, MAY, 32 },
  { SYS_symlinkat, 0, TEXT, 0 }, { SYS_symlinkat, 2, TEXT, 0 }, { SYS_linkat, 1, TEXT, 0 }, { SYS_linkat, 3, TEXT, 0 },
  { SYS_renameat, 1, TEXT, 0 }, { SYS_renameat, 3, TEXT, 0 }, { SYS_renameat2, 1, TEXT, 0 }, { SYS_renameat2, 3, TEXT, 0 },
  { SYS_chdir, 0, TEXT, 0 }, { SYS_truncate, 0, TEXT, 0 }, { SYS_mount, 0, MAY_TEXT, 0 }, { SYS_mount, 1, TEXT, 0 },
  { SYS_mount, 2, MAY_TEXT, 0 },
  { SYS_ppoll, 2, MAY, 16 }, { SYS_ppoll, 3, MAY, 8 }, { SYS_pselect6, 1, MAY, 4 }, { SYS_pselect6, 2, MAY, 4 },
  { SYS_pselect6, 3, MAY, 4 }, { SYS_pselect6, 4, MAY, 16 }, { SYS_pselect6, 5, MAY, 4 },
  { SYS_nanosleep, 0, ROOM, 16 }, { SYS_nanosleep, 1, MAY, 16 }, { SYS_clock_nanosleep, 2, ROOM, 16 },
  { SYS_clock_nanosleep, 3, MAY, 16 }, { SYS_clock_gettime, 1, ROOM, 16 }, { SYS_clock_getres, 1, MAY, 16 },
  { SYS_clock_settime, 1, ROOM, 16 }, { SYS_gettimeofday, 0, MAY, 16 }, { SYS_gettimeofday, 1, MAY, 8 },
  { SYS_getcpu, 0, MAY, 4 }, { SYS_getcpu, 1, MAY, 4 },
  { SYS_execve, 0, TEXT, 0 }, { SYS_execve, 1, LIST, 0 }, { SYS_execve, 2, LIST, 0 },
  { SYS_execveat, 1, TEXT, 0 }, { SYS_execveat, 2, LIST, 0 }, { SYS_execveat, 3, LIST, 0 },
  { SYS_sigaltstack, 0, MAY, sizeof(stack_t) }, { SYS_sigaltstack, 1, MAY, sizeof(stack_t) },
  { SYS_rt_sigaction, 1, MAY, 20 }, { SYS_rt_sigaction, 2, MAY, 20 },
  { SYS_rt_sigprocmask, 1, MAY, 8 }, { SYS_rt_sigprocmask, 2, MAY, 8 }, { SYS_rt_sigsuspend, 0, ROOM, 8 },
  { SYS_rt_sigpending, 0, ROOM, 8 }, { SYS_rt_sigtimedwait, 0, ROOM, 8 },
  { SYS_rt_sigtimedwait, 1, MAY, sizeof(siginfo_t) }, { SYS_rt_sigtimedwait, 2, MAY, 16 },
};

static int bad_list(const char *const *list) {
  for (; list; list++) {
    if (__orivon_bad(list, sizeof *list)) return 1;
    if (!*list) return 0;
    if (__orivon_bad_string(*list)) return 1;
  }
  return 0;
}

// The calls whose room is as long as another argument says.
static int bad_counted(long number, const unsigned long *word) {
  switch (number) {
    case SYS_getdents64: return __orivon_bad((void *)word[1], word[2]);
    case SYS_ppoll: return word[1] <= 0x10000 && __orivon_bad((void *)word[0], word[1] * 8);
    case SYS_epoll_pwait:
    // As Linux, a descriptor that is not open is told first.
    case SYS_epoll_pwait2: return (int)word[2] > 0 && __orivon_bad((void *)word[1], 12) && fcntl((int)word[0], F_GETFD) >= 0;
    // EPOLL_CTL_DEL (2) reads no event.
    case SYS_epoll_ctl: return word[1] != 2 && word[3] && __orivon_bad((void *)word[3], 12);
    case SYS_mincore: return word[1] && __orivon_bad((void *)word[2], (word[1] - 1) / 65536 + 1);
  }
  return 0;
}

hidden int __orivon_sys_bad(long number, va_list *ap) {
  unsigned long word[6] = { 0 };
  int places = 0;
  for (unsigned i = 0; i < sizeof table / sizeof *table; i++)
    if (table[i].number == number && table[i].place >= places) places = table[i].place + 1;
  switch (number) {
    case SYS_getdents64: case SYS_mincore: places = 3; break;
    case SYS_epoll_pwait: case SYS_epoll_pwait2: places = 3; break;
    case SYS_epoll_ctl: places = 4; break;
    case SYS_ppoll: places = places > 2 ? places : 2; break;
  }
  if (!places) return 0;
  va_list list;
  va_copy(list, *ap);
  for (int i = 0; i < places; i++) word[i] = va_arg(list, unsigned long);
  va_end(list);
  for (unsigned i = 0; i < sizeof table / sizeof *table; i++) {
    const struct taken *t = &table[i];
    if (t->number != number) continue;
    const void *at = (const void *)word[t->place];
    int bad = t->kind == TEXT ? __orivon_bad_string(at)
      : t->kind == MAY_TEXT ? at && __orivon_bad_string(at)
      : t->kind == ROOM ? __orivon_bad(at, t->bytes)
      : t->kind == MAY ? at && __orivon_bad(at, t->bytes)
      : bad_list(at);
    if (bad) return 1;
  }
  return bad_counted(number, word);
}
