// build: fork
// limit: 60
// What a vfork child changes is its own, and what another thread of the parent changes meanwhile stays: handlers,
// dispositions and the working folder. The child waits for the other thread, so the order is always the same.
// covers: f:chdir f:getcwd
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static _Atomic int in_child, done;
static volatile sig_atomic_t got;
static void theirs(int sig) { got += sig; }
static void mine(int sig) { got += 1000 + sig; }

static void set(int sig, void (*h)(int)) {
  struct sigaction a = {.sa_handler = h};
  sigaction(sig, &a, 0);
}
static const char *what(int sig) {
  struct sigaction a;
  sigaction(sig, 0, &a);
  return a.sa_handler == SIG_DFL ? "default" : a.sa_handler == SIG_IGN ? "ignored" : a.sa_handler == theirs ? "the thread's" : a.sa_handler == mine ? "the main one's" : "another";
}

static char start[4096];
static int folder_changes;

static void *other(void *arg) {
  while (!in_child) sched_yield();
  set(SIGTERM, theirs);
  set(SIGWINCH, SIG_IGN);
  if (folder_changes) chdir("there");
  // A signal to the parent's thread while the child has reset this one: the parent's handler answers it, whether at
  // once or when the vfork is over.
  got = 0;
  raise(SIGHUP);
  done = 1;
  return 0;
}

static void round_(int child_changes_folder, int thread_changes_folder) {
  char path[4096];
  pthread_t t;
  set(SIGTERM, SIG_DFL);
  set(SIGWINCH, SIG_DFL);
  set(SIGINT, mine);
  set(SIGHUP, mine);
  chdir(start);
  in_child = done = 0;
  folder_changes = thread_changes_folder;
  pthread_create(&t, 0, other, 0);
  pid_t pid = vfork();
  if (pid == 0) {
    set(SIGINT, SIG_IGN);
    set(SIGHUP, SIG_DFL);
    if (child_changes_folder) chdir("here");
    in_child = 1;
    while (!done) sched_yield();
    _exit(0);
  }
  waitpid(pid, 0, 0);
  pthread_join(t, 0);
  printf("child %s folder, thread %s folder\n", child_changes_folder ? "changes the" : "keeps the", thread_changes_folder ? "changes the" : "keeps the");
  printf("  SIGTERM: %s, SIGWINCH: %s, SIGINT: %s, SIGHUP: %s\n", what(SIGTERM), what(SIGWINCH), what(SIGINT), what(SIGHUP));
  const char *now = getcwd(path, sizeof path);
  const char *name = now ? strrchr(now, '/') : 0;
  printf("  folder: %s\n", !now ? "?" : !strcmp(now, start) ? "the first" : name + 1);
  for (int i = 0; i < 100000 && got != 1000 + SIGHUP; i++) sched_yield();
  printf("  a signal during the vfork: %s\n", got == 1000 + SIGHUP ? "the handler ran" : "lost");
  got = 0;
  kill(getpid(), SIGTERM);
  kill(getpid(), SIGINT);
  while (got != SIGTERM + 1000 + SIGINT) sched_yield();
  printf("  both handlers ran\n");
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  if (!getcwd(start, sizeof start)) return 1;
  mkdir("here", 0700);
  mkdir("there", 0700);
  round_(0, 0);
  round_(1, 0);
  round_(0, 1);
  round_(1, 1);
  chdir(start);
  rmdir("here");
  rmdir("there");
  return 0;
}
