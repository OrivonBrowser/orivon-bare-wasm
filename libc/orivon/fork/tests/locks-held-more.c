// build: fork
// limit: 120
// linux: no, glibc leaves the children of these hung: it promises them nothing
// locks-held.c again with what musl frees in a fork's child and glibc does not: the time zone, locales, random(), syslog
// and atexit. A child that hangs here is one of this library's locks left held.
#define _GNU_SOURCE
#include <fcntl.h>
#include <locale.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#define FORKS 40

static _Atomic int stop;
static FILE *shared;

static void heap(void) { char *volatile p = malloc(64); free(p); }
static void dispositions(void) {
  struct sigaction old, ign = {.sa_handler = SIG_IGN};
  sigaction(SIGUSR2, &ign, &old);
  sigaction(SIGUSR2, &old, 0);
}
static void clocks(void) { time_t now = 1000000; struct tm tm; localtime_r(&now, &tm); tzset(); }
static void locales(void) { locale_t l = newlocale(LC_ALL_MASK, "C.UTF-8", 0); if (l) freelocale(l); setlocale(LC_ALL, "C"); }
static void randoms(void) { srandom(1); random(); }
static void logs(void) { openlog("t", 0, LOG_USER); closelog(); }
static void nothing(void) {}
static void exits(void) { atexit(nothing); usleep(100); }

static const struct { const char *name; void (*step)(void); } kinds[] = {
  {"localtime", clocks},
  {"locale", locales},
  {"random", randoms},
  {"syslog", logs},
  {"atexit", exits},
};

static void *churn(void *arg) {
  void (*step)(void) = kinds[(long)arg].step;
  while (!stop) step();
  return 0;
}

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  shared = fopen("/dev/null", "w");
  for (long k = 0; k < (long)(sizeof kinds / sizeof *kinds); k++) {
    if (argc > 1 && strcmp(argv[1], kinds[k].name)) continue;
    pthread_t t;
    stop = 0;
    pthread_create(&t, 0, churn, (void *)k);
    const char *result = "ok";
    for (int i = 0; i < FORKS; i++) {
      pid_t pid = fork();
      if (pid == 0) {
        alarm(3);
        kinds[k].step();
        heap();
        dispositions();
        _exit(0);
      }
      int status;
      if (pid < 0 || waitpid(pid, &status, 0) != pid) { result = "fork failed"; break; }
      if (!WIFEXITED(status) || WEXITSTATUS(status)) { result = WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM ? "the child hung" : "the child died"; break; }
    }
    stop = 1;
    pthread_join(t, 0);
    printf("%s: %s\n", kinds[k].name, result);
  }
  return 0;
}
