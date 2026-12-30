// build: fork
// covers: f:pthread_cancel f:pthread_create f:pthread_join f:pthread_mutex_trylock f:pthread_mutex_unlock f:pthread_setcancelstate
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <time.h>
#include <unistd.h>
static int p[2]; static sem_t sem; static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t c = PTHREAD_COND_INITIALIZER;
static void cleanup(void *x) { printf(" cleanup %s", (char *)x); }
static void unlock(void *x) { pthread_mutex_unlock(x); printf(" unlocked"); }
static void dtor(void *x) { printf(" dtor"); }
static pthread_key_t key;
static void *block(void *arg) {
  int what = (int)(long)arg; char b; pthread_setspecific(key, "v");
  pthread_cleanup_push(cleanup, "h");
  switch (what) {
    case 0: read(p[0], &b, 1); break;
    case 1: sleep(100); break;
    case 2: sem_wait(&sem); break;
    case 3: pthread_mutex_lock(&m); pthread_cleanup_push(unlock, &m); for (;;) pthread_cond_wait(&c, &m); pthread_cleanup_pop(1); break;
    case 4: { struct pollfd f = {p[0], POLLIN, 0}; poll(&f, 1, -1); break; }
    case 5: { fd_set s; FD_ZERO(&s); FD_SET(p[0], &s); select(p[0]+1, &s, 0, 0, 0); break; }
    case 6: pause(); break;
    case 7: { sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR1); int n; sigwait(&s, &n); break; }
    case 8: for (;;) pthread_testcancel(); break;
    case 9: nanosleep(&(struct timespec){100, 0}, 0); break;
    case 10: { int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = {.sin_family = AF_INET}; a.sin_addr.s_addr = htonl(0x7f000001); bind(l, (void *)&a, sizeof a); listen(l, 1); accept(l, 0, 0); break; }
  }
  pthread_cleanup_pop(0);
  return "returned";
}
static void *disabled(void *arg) {
  int old; pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &old); usleep(200000); printf(" slept"); pthread_setcancelstate(old, 0);
  pthread_testcancel(); return "returned";
}
static void *asynch(void *arg) { pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, 0); struct timespec t; for (;;) clock_gettime(CLOCK_MONOTONIC, &t), getppid(); return 0; }
static void *self(void *arg) { pthread_cancel(pthread_self()); pthread_testcancel(); return "returned"; }
int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  pipe(p); sem_init(&sem, 0, 0); pthread_key_create(&key, dtor);
  sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR1); pthread_sigmask(SIG_BLOCK, &s, 0);
  for (int i = 0; i <= 10; i++) {
    pthread_t t; void *r; printf("%d:", i); pthread_create(&t, 0, block, (void *)(long)i); usleep(100000);
    int e = pthread_cancel(t); int j = pthread_join(t, &r); printf(" %d %d canceled %d\n", e, j, r == PTHREAD_CANCELED);
  }
  printf("mutex free %d\n", pthread_mutex_trylock(&m));
  pthread_t t; void *r;
  pthread_create(&t, 0, disabled, 0); usleep(50000); pthread_cancel(t); pthread_join(t, &r); printf(" disabled %d\n", r == PTHREAD_CANCELED);
  pthread_create(&t, 0, asynch, 0); usleep(50000); pthread_cancel(t); pthread_join(t, &r); printf("async %d\n", r == PTHREAD_CANCELED);
  pthread_create(&t, 0, self, 0); pthread_join(t, &r); printf(" self %d\n", r == PTHREAD_CANCELED);
  return 0;
}
