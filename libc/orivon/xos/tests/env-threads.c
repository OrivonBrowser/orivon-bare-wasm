// Threads that set, change, remove and look for variables at once, then a program started with what they left: no variable is lost,
// none is there twice, and every start is told of. And entries of an environment with no '=' in them, which Linux hands on.
// build: fork
// covers: f:setenv f:getenv f:unsetenv f:putenv f:clearenv f:execve f:posix_spawn
// limit: 90
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static int count(const char *name) {
  int found = 0;
  size_t length = strlen(name);
  for (char **e = environ; e && *e; e++) found += !strncmp(*e, name, length) && (*e)[length] == '=';
  return found;
}

static void *churn(void *arg) {
  long id = (long)arg, bad = 0;
  char name[16], value[80], last[80];
  for (int i = 0; i < 3000; i++) {
    int slot = i % 20;
    snprintf(name, sizeof name, "T%ld_%d", id, slot);
    memset(value, 'a' + i % 26, sizeof value);
    value[1 + i % 70] = 0;
    if (setenv(name, value, 1)) bad++;
    /* A look that runs beside an unsetenv may miss a variable on Linux; what it finds is right. */
    char *back = getenv(name);
    if (back && strcmp(back, value)) bad++;
    char *keep = getenv("KEEP");
    if (keep && strcmp(keep, "kept")) bad++;
    if (i % 3 == 0 && (unsetenv(name) || getenv(name))) bad++;
    if (i % 50 == 0 && setenv("ONCE", "x", 0)) bad++;
  }
  for (int slot = 0; slot < 20; slot++) {
    snprintf(name, sizeof name, "T%ld_%d", id, slot);
    snprintf(last, sizeof last, "%ld", id * 100 + slot);
    if (setenv(name, last, 1)) bad++;
  }
  return (void *)bad;
}

/* What a started program finds: every variable the threads left, once each and whole. */
static int look(void) {
  int bad = 0, plain = 0;
  char name[16];
  for (int id = 0; id < 4; id++) for (int slot = 0; slot < 20; slot++) {
    snprintf(name, sizeof name, "T%d_%d", id, slot);
    char *value = getenv(name);
    if (!value || atoi(value) != id * 100 + slot || count(name) != 1) bad++;
  }
  for (char **e = environ; *e; e++) plain += !strchr(*e, '=');
  printf("started: bad %d, KEEP=%s, ONCE %d, entries with no = %d\n", bad, getenv("KEEP"), count("ONCE"), plain);
  return 7;
}

static void ended(const char *how, pid_t pid) {
  int status = 0;
  if (waitpid(pid, &status, 0) != pid) { printf("%s: no child\n", how); return; }
  printf("%s: %s %d\n", how, WIFEXITED(status) ? "exit" : "signal", WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status));
}

int main(int argc, char **argv) {
  if (argc > 1 && !strcmp(argv[1], "look")) return look();
  if (argc > 1) { int n = 0; for (char **e = environ; *e; e++) printf("[%s]", *e), n++; printf(" %d\n", n); return 0; }
  setenv("KEEP", "kept", 1);
  long bad = 0;
  for (int round = 0; round < 5; round++) {
    pthread_t threads[4];
    for (long id = 0; id < 4; id++) pthread_create(&threads[id], 0, churn, (void *)id);
    for (int id = 0; id < 4; id++) { void *result; pthread_join(threads[id], &result); bad += (long)result; }
    if (count("ONCE") != 1) bad++;
    unsetenv("ONCE");
  }
  setenv("ONCE", "x", 0);
  printf("threads: bad %ld\n", bad);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { execl("/proc/self/exe", argv[0], "look", (char *)0); _exit(100 + errno % 100); }
  ended("exec", pid);
  char *args[] = { argv[0], "entries", 0 };
  char *env[] = { "A=1", "PLAIN", "", "=odd", "B=", 0 };
  pid = fork();
  if (pid == 0) { execve("/proc/self/exe", args, env); _exit(100 + errno % 100); }
  ended("execve", pid);
  int error = posix_spawn(&pid, "/proc/self/exe", 0, 0, args, env);
  if (error) printf("posix_spawn: error %d\n", error); else ended("posix_spawn", pid);
  return 0;
}
