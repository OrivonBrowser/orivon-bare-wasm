// build: fork
// limit: 120
// fork() while another thread is inside the library: the child must find none of its locks held. A thread does one thing
// over and over, the main thread forks, and each child does that thing too; alarm() tells a child that hangs.
// covers: f:fopen f:pthread_join f:waitpid
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define FORKS 40

static _Atomic int stop;
static FILE *shared;


static void heap(void) { char *volatile p = malloc(64); free(p); }
static void heap_large(void) { char *volatile p = malloc(1 << 20); p = realloc(p, 2 << 20); free(p); }
static void maps(void) {
  void *p = mmap(0, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (p != MAP_FAILED) munmap(p, 65536);
}
static void brk_(void) { if (sbrk(4096) != (void *)-1) sbrk(-4096); }
static void dispositions(void) {
  struct sigaction old, ign = {.sa_handler = SIG_IGN};
  sigaction(SIGUSR2, &ign, &old);
  sigaction(SIGUSR2, &old, 0);
}
static void masks(void) {
  sigset_t set, old;
  sigemptyset(&set);
  sigaddset(&set, SIGUSR1);
  pthread_sigmask(SIG_BLOCK, &set, &old);
  pthread_sigmask(SIG_SETMASK, &old, 0);
}
static void stream(void) { fputs("x", shared); fflush(shared); }
static void held_stream(void) { flockfile(shared); usleep(200); fputc('y', shared); funlockfile(shared); }
static void streams(void) { FILE *f = fopen("/dev/null", "w"); if (f) { fputs("z", f); fclose(f); } }
static void out(void) { flockfile(stdout); usleep(200); funlockfile(stdout); }
static void outs(void) { flockfile(stdout); usleep(200); funlockfile(stdout); }
static void folder(void) { char path[4096]; if (getcwd(path, sizeof path)) chdir(path); }
static void names(void) { struct stat s; stat("/tmp", &s); int fd = open("/dev/null", O_RDONLY); if (fd >= 0) close(fd); }
static void keys(void) { pthread_key_t k; if (!pthread_key_create(&k, 0)) pthread_key_delete(k); }
static void forks_handlers(void) { static int n; if (n++ < 200) pthread_atfork(0, 0, 0); usleep(50); }
static void *brief(void *arg) { return arg; }
static void threads(void) { pthread_t t; if (!pthread_create(&t, 0, brief, 0)) pthread_join(t, 0); }

static const struct { const char *name; void (*step)(void); } kinds[] = {
  {"malloc", heap},
  {"large malloc", heap_large},
  {"mmap", maps},
  {"sbrk", brk_},
  {"sigaction", dispositions},
  {"sigmask", masks},
  {"stream", stream},
  {"flockfile", held_stream},
  {"fopen", streams},
  {"stdout", out},
  {"stdout again", outs},
  {"getcwd", folder},
  {"open", names},
  {"pthread keys", keys},
  {"atfork", forks_handlers},
  {"threads", threads},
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
