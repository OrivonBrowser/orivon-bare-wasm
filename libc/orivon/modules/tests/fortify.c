// The checked calls of _FORTIFY_SOURCE, the stack protector and getentropy: a call with room does what the plain one does,
// and one without ends the program by SIGABRT, saying so.
// covers: f:getentropy
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern void *__memcpy_chk(void *, const void *, size_t, size_t);
extern char *__strcpy_chk(char *, const char *, size_t);
extern char *__strncat_chk(char *, const char *, size_t, size_t);
extern int __sprintf_chk(char *, int, size_t, const char *, ...);
extern int __snprintf_chk(char *, size_t, int, size_t, const char *, ...);
extern int __printf_chk(int, const char *, ...);
extern ssize_t __read_chk(int, void *, size_t, size_t);
extern int __register_atfork(void (*)(void), void (*)(void), void (*)(void), void *);

static void say(void) { write(1, "atfork\n", 7); }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  char room[16];
  __memcpy_chk(room, "abc", 4, sizeof room);
  __strcpy_chk(room, "abc", sizeof room);
  __strncat_chk(room, "defgh", 2, sizeof room);
  printf("%s\n", room);
  printf("%d %s\n", __sprintf_chk(room, 1, sizeof room, "%d", 1234), room);
  printf("%d %s\n", __snprintf_chk(room, 4, 1, sizeof room, "%d", 123456), room);
  __printf_chk(1, "%s\n", "printf_chk");
  printf("register_atfork: %d\n", __register_atfork(say, 0, 0, 0));
  unsigned char seed[32];
  printf("getentropy: %d\n", getentropy(seed, sizeof seed));
  int much = getentropy(seed, 300);
  printf("getentropy of too much: %d %d\n", much, errno == EIO);
  pid_t child = vfork();
  if (child == 0) { execl("/nothing", "nothing", (char *)0); _exit(5); }
  int status = 0;
  waitpid(child, &status, 0);
  printf("child: %d\n", WEXITSTATUS(status));
  volatile size_t n = 40;
  __memcpy_chk(room, "0123456789012345678901234567890123456789", n, sizeof room);
  printf("not reached\n");
  return 0;
}
