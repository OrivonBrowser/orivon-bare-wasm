// The WASIX calls on signals, called as they are: proc_raise, callback_signal, proc_signal, proc_raise_interval, proc_signals_get.
// linux: no, these are WASIX calls
// build: fork
// covers: w:proc_raise w:callback_signal w:proc_signal w:proc_raise_interval w:proc_signals_get w:proc_signals_sizes_get
#include <signal.h>
#include <spawn.h>
#include <time.h>
#include <sys/wait.h>
#include <wasi/api.h>
#include <wasi/api_wasix.h>
#include "t.h"

static volatile int runs[65], raw[65];
static void h(int s) { runs[s]++; }
__attribute__((export_name("my_signals"))) void my_signals(int s) { raw[s]++; }
static void msleep(int m) { struct timespec t = {m / 1000, (m % 1000) * 1000000L}; while (nanosleep(&t, &t) && errno == EINTR) ; }
static long long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }

static void list(const char *what) {
  __wasi_size_t n = 999; int e = __wasi_proc_signals_sizes_get(&n);
  __wasi_signal_disposition_t d[64]; memset(d, 0x55, sizeof d); int e2 = __wasi_proc_signals_get((uint8_t *)d);
  printf("%s: sizes %d get %d count %d:", what, e, e2, (int)n);
  for (unsigned i = 0; i < n && i < 64; i++) printf(" %d=%d", d[i].sig, d[i].disp);
  putchar('\n'); fflush(stdout);
}

int main(int argc, char **argv) {
  if (argc > 1) { list(argv[1]); return 0; }
  alarm(60);
  signal(SIGUSR1, h); signal(SIGUSR2, h);
  SAY("proc_raise %d", __wasi_proc_raise(__WASI_SIGNAL_USR1)); msleep(20); SAY("handler ran %d", runs[SIGUSR1]);
  SAY("proc_raise 0 %d", __wasi_proc_raise(0)); SAY("proc_raise 200 is an error %d", __wasi_proc_raise(200) != 0);
  SAY("proc_signal self %d", __wasi_proc_signal(getpid(), __WASI_SIGNAL_USR2)); msleep(20); SAY("handler ran %d", runs[SIGUSR2]);
  SAY("proc_signal probe %d", __wasi_proc_signal(getpid(), 0)); SAY("proc_signal nobody %d", __wasi_proc_signal(999999, __WASI_SIGNAL_USR1)); SAY("proc_signal bad %d", __wasi_proc_signal(getpid(), 200) != 0);
  pid_t c = fork(); if (c == 0) { for (;;) msleep(10); }
  msleep(50); SAY("proc_signal child term %d", __wasi_proc_signal(c, __WASI_SIGNAL_TERM)); int st; waitpid(c, &st, 0); SAY("child ended by term %d", WIFSIGNALED(st) && WTERMSIG(st) == SIGTERM);

  runs[SIGUSR1] = 0; long long t0 = ms(); SAY("interval once %d", __wasi_proc_raise_interval(__WASI_SIGNAL_USR1, 100000000ULL, 0));
  while (!runs[SIGUSR1] && ms() - t0 < 3000) msleep(5); SAY("after long enough %d", ms() - t0 >= 99); msleep(300); SAY("once %d", runs[SIGUSR1]);
  runs[SIGUSR1] = 0; SAY("interval repeating %d", __wasi_proc_raise_interval(__WASI_SIGNAL_USR1, 20000000ULL, 1));
  for (t0 = ms(); runs[SIGUSR1] < 5 && ms() - t0 < 3000;) msleep(5); SAY("repeated %d", runs[SIGUSR1] >= 5);
  SAY("interval cancel %d", __wasi_proc_raise_interval(__WASI_SIGNAL_USR1, 0, 0)); int was = runs[SIGUSR1]; msleep(150); SAY("stopped %d", runs[SIGUSR1] <= was + 1);
  runs[SIGUSR1] = runs[SIGUSR2] = 0; __wasi_proc_raise_interval(__WASI_SIGNAL_USR1, 3000000000ULL, 0); __wasi_proc_raise_interval(__WASI_SIGNAL_USR1, 30000000ULL, 0); __wasi_proc_raise_interval(__WASI_SIGNAL_USR2, 30000000ULL, 0);
  msleep(200); SAY("set again replaces: usr1 %d; another signal has its own: usr2 %d", runs[SIGUSR1], runs[SIGUSR2]);

  list("nothing ignored but what was set");
  signal(SIGHUP, SIG_IGN); signal(SIGINT, SIG_IGN); signal(SIGINT, SIG_DFL);
  list("after ignoring hup in itself");
  char *a[] = {argv[0], "started with hup ignored", NULL}; pid_t s; posix_spawn(&s, "/proc/self/exe", NULL, NULL, a, NULL); waitpid(s, &st, 0);
  c = fork(); if (c == 0) { execl("/proc/self/exe", argv[0], "after exec", (char *)0); _exit(1); } waitpid(c, &st, 0);

  signal(SIGHUP, SIG_DFL);
  __wasi_callback_signal("my_signals");
  __wasi_proc_raise(__WASI_SIGNAL_USR1); msleep(20); __wasi_proc_signal(getpid(), __WASI_SIGNAL_HUP); msleep(20);
  SAY("own callback: usr1 %d hup %d", raw[__WASI_SIGNAL_USR1], raw[__WASI_SIGNAL_HUP]);
  SAY("still alive");
  return 0;
}
