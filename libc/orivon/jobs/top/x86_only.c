// The x86 calls that asm-generic has no number for: what Linux answers an ordinary user.
#include <errno.h>
#include <sys/io.h>

int ioperm(unsigned long from, unsigned long num, int turn_on) {
  if (from + num <= from || from + num > 65536) {
    errno = EINVAL;
    return -1;
  }
  if (!turn_on) return 0;
  errno = EPERM;
  return -1;
}

int iopl(int level) {
  if (level < 0 || level > 3) {
    errno = EINVAL;
    return -1;
  }
  if (level == 0) return 0;
  errno = EPERM;
  return -1;
}

int arch_prctl(int code, unsigned long address) {
  errno = EINVAL;
  return -1;
}
