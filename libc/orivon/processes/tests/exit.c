// exit, _exit, quick_exit and abort: who is called, what is flushed, what the parent reads.
// build: fork
// covers: f:exit f:quick_exit f:abort
#include "common.h"
#include <pthread.h>
#include <setjmp.h>
static void say(const char *s) { if (write(1, s, strlen(s)) < 0) _exit(1); }
static void a1(void) { say("atexit 1\n"); }
static void a2(void) { say("atexit 2\n"); }
static void late(void) { say("registered during exit\n"); }
static void a3(void) { say("atexit 3\n"); atexit(late); }
static void q1(void) { say("quick 1\n"); }
static void q2(void) { say("quick 2\n"); }
static int count;
static void many(void) { count++; }
static void report(void) { char b[40]; snprintf(b, sizeof b, "handlers ran %d\n", count); say(b); }
static void onabrt(int s) { (void)s; say("abort handler\n"); }
static jmp_buf jb;
static void jump(int s) { (void)s; longjmp(jb, 1); }
static void exit_again(void) { say("exit inside atexit\n"); _exit(21); }
static void *thread_exit(void *a) { exit((int)(long)a); }
static void __attribute__((destructor)) dtor(void) { say("destructor\n"); }

#define IN_CHILD(label, body) do { fflush(stdout); pid_t p_ = fork(); if (p_ == 0) { body; _exit(66); } await(label, p_); } while (0)

int main(void) {
  IN_CHILD("exit order", (atexit(a1), atexit(a2), atexit(a3), fputs("buffered ", stdout), exit(3)));
  IN_CHILD("_exit skips", (atexit(a1), fputs("never seen", stdout), _exit(4)));
  IN_CHILD("quick_exit", (atexit(a1), at_quick_exit(q1), at_quick_exit(q2), fputs("never seen", stdout), quick_exit(5)));
  IN_CHILD("exit 256+7", exit(263));
  IN_CHILD("exit -1", exit(-1));
  IN_CHILD("quick_exit 300", quick_exit(300));
  IN_CHILD("abort", abort());
  IN_CHILD("abort ignored", (signal(SIGABRT, SIG_IGN), abort()));
  IN_CHILD("abort handled", (signal(SIGABRT, onabrt), abort()));
  IN_CHILD("abort blocked", ({ sigset_t s; sigemptyset(&s); sigaddset(&s, SIGABRT); sigprocmask(SIG_BLOCK, &s, 0); abort(); }));
  IN_CHILD("abort jumped out of", ({ signal(SIGABRT, jump); if (!setjmp(jb)) abort(); say("jumped\n"); _exit(8); }));
  IN_CHILD("abort no atexit", (atexit(a1), fputs("lost?", stdout), abort()));
  IN_CHILD("100 atexit", ({ atexit(report); for (int i = 0; i < 100; i++) if (atexit(many)) say("atexit refused\n"); exit(0); }));
  IN_CHILD("_exit in atexit", (atexit(a1), atexit(exit_again), atexit(a2), exit(1)));
  IN_CHILD("exit from a thread", ({ pthread_t t; atexit(a1); pthread_create(&t, 0, thread_exit, (void *)11L); for (;;) pause(); }));
  IN_CHILD("main returns from pthread_exit", ({ pthread_exit(0); }));
  atexit(a1);
  printf("end ");
  return 12;
}
