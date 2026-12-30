// build: fork
// covers: p:/proc/stat
// The first line of /proc/stat counts what the processors did: it moves while a program computes, is still while all sleep, and never goes back, also when a
// program that has ended is waited for. A meter takes the difference of two reads.
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct cpu { long busy, idle; int fields; };
static struct cpu parse(const char *text) {
  long v[10] = {0};
  struct cpu c = {0};
  c.fields = sscanf(text, "cpu %ld %ld %ld %ld %ld %ld %ld %ld %ld %ld", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, v + 9);
  c.busy = v[0] + v[1] + v[2]; c.idle = v[3];
  return c;
}
static struct cpu now(void) {
  static char text[1 << 16];
  int fd = open("/proc/stat", O_RDONLY), n = 0, got;
  while ((got = read(fd, text + n, sizeof text - 1 - n)) > 0) n += got;
  close(fd);
  text[n] = 0;
  return parse(text);
}
static volatile double sink;
/* Until this much of its own processor time is used. */
static void burn(int ms) {
  struct timespec t;
  do {
    for (int i = 0; i < 100000; i++) sink += i;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  } while (t.tv_sec * 1000 + t.tv_nsec / 1000000 < ms);
}
static void *thread(void *arg) { burn(300); return arg; }
static void yes(const char *what, int is) { printf("%s: %s\n", what, is ? "yes" : "no"); fflush(stdout); }

int main(void) {
  struct cpu first = now(), a = first, b;
  yes("ten counts", a.fields == 10);
  burn(400); b = now();
  yes("a loop is counted", b.busy - a.busy >= 25);
  a = b;
  FILE *file = fopen("/proc/stat", "r");
  char line[512], other[512];
  fgets(line, sizeof line, file);
  pthread_t t[2];
  for (int i = 0; i < 2; i++) pthread_create(t + i, 0, thread, 0);
  for (int i = 0; i < 2; i++) pthread_join(t[i], 0);
  rewind(file); fgets(other, sizeof other, file);
  yes("two threads, read again by rewind", parse(other).busy - parse(line).busy >= 40);
  a = now();
  yes("never back once they are gone", a.busy >= parse(other).busy);
  pid_t child = fork();
  if (child == 0) { burn(400); _exit(0); }
  usleep(350000);
  b = now();
  yes("a child is counted while it runs", b.busy - a.busy >= 15);
  waitpid(child, 0, 0);
  struct cpu c = now();
  yes("and once it is waited for", c.busy - a.busy >= 30 && c.busy >= b.busy);
  sleep(1);
  b = now();
  yes("idle time never goes back", b.idle >= c.idle);
  yes("procs and processors", strstr(line, "cpu ") == line);
  return 0;
}
