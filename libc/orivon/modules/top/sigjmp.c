#define _GNU_SOURCE
#include <setjmp.h>
#include <signal.h>

struct __jmp_buf_tag *__orivon_sigsave(sigjmp_buf buf, int save) {
  buf->__fl = save != 0;
  if (save) pthread_sigmask(SIG_SETMASK, 0, (sigset_t *)buf->__ss);
  return buf;
}
