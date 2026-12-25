// Thread functions and signal handlers declared with no parameter, as much C written before prototypes does.
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static volatile int handled;

static void *thread() { return (void *)7; }
static void *exits() { pthread_exit((void *)8); }
static void *plain(void *arg) { return (void *)((intptr_t)arg + 1); }
static void handler() { handled++; }
static char stack[65536];
static volatile int on_alternate;
static void placed() { char here; on_alternate = &here >= stack && &here < stack + sizeof stack; }

static int cleaned, destroyed;
static void cleanup() { cleaned++; }
static void destructor() { destroyed++; }
static pthread_key_t key;
static void *tidies(void *arg) {
  pthread_setspecific(key, &key);
  pthread_cleanup_push(cleanup, 0);
  pthread_cleanup_pop(1);
  pthread_cleanup_push(cleanup, 0);
  pthread_exit(0);
  pthread_cleanup_pop(0);
  return 0;
}

static void run(const char *label, void *(*start)(void *), void *arg) {
  pthread_t id;
  void *result = 0;
  int made = pthread_create(&id, 0, start, arg);
  pthread_join(id, &result);
  printf("%s %d %d\n", label, made, (int)(intptr_t)result);
}

int main(void) {
  run("no parameter", thread, 0);
  run("no parameter, exits", exits, 0);
  run("with parameter", plain, (void *)4);

  pthread_key_create(&key, destructor);
  run("tidies", tidies, 0);
  printf("cleaned %d destroyed %d\n", cleaned, destroyed);

  signal(SIGUSR1, handler);
  raise(SIGUSR1);
  struct sigaction action = {0};
  action.sa_handler = handler;
  action.sa_flags = SA_SIGINFO;
  sigaction(SIGUSR2, &action, 0);
  raise(SIGUSR2);
  stack_t alternate = {.ss_sp = stack, .ss_size = sizeof stack};
  sigaltstack(&alternate, 0);
  action.sa_flags = SA_ONSTACK;
  sigaction(SIGHUP, &action, 0);
  raise(SIGHUP);
  action.sa_handler = placed;
  sigaction(SIGQUIT, &action, 0);
  raise(SIGQUIT);
  printf("handled %d, on the alternate stack %d\n", handled, on_alternate);
  return 0;
}
