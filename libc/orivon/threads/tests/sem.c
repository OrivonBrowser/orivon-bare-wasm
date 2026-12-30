// Semaphores: unnamed and named, limits, timeouts, signals, two programs' worth of counting.
// covers: f:sem_init f:sem_destroy f:sem_wait f:sem_trywait f:sem_timedwait f:sem_post f:sem_getvalue f:sem_open f:sem_close f:sem_unlink b:41
#include <semaphore.h>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
static const char *E(void) { switch (errno) { case EINVAL: return "EINVAL"; case EAGAIN: return "EAGAIN"; case ETIMEDOUT: return "ETIMEDOUT"; case EINTR: return "EINTR"; case EEXIST: return "EEXIST"; case ENOENT: return "ENOENT"; case EOVERFLOW: return "EOVERFLOW"; case ENAMETOOLONG: return "ENAMETOOLONG"; case EACCES: return "EACCES"; } static char b[16]; sprintf(b, "errno%d", errno); return b; }
#define P(l, x) do { errno = 0; int r_ = (x); printf(l " %s\n", r_ == 0 ? "0" : r_ == -1 ? E() : "odd"); } while (0)
static sem_t S, A, B; static long q[16], head, tail; static sem_t full, empty; static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER; static long sum;
static void *prod(void *a) { for (long i = 1; i <= 5000; i++) { sem_wait(&empty); pthread_mutex_lock(&M); q[head++ % 16] = i; pthread_mutex_unlock(&M); sem_post(&full); } return 0; }
static void *cons(void *a) { for (long i = 1; i <= 5000; i++) { sem_wait(&full); pthread_mutex_lock(&M); sum += q[tail++ % 16]; pthread_mutex_unlock(&M); sem_post(&empty); } return 0; }
static void *poster(void *a) { usleep(50000); sem_post(a); return 0; }
static volatile int handled; static void onsig(int s) { handled++; }
static pthread_t mainth; static void *kicker(void *a) { usleep(80000); pthread_kill(mainth, SIGUSR1); usleep(300000); sem_post(&S); return 0; }
static void *waiter(void *a) { sem_wait(a); return 0; }
static struct timespec after(long ms) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += ms / 1000; t.tv_nsec += ms % 1000 * 1000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; } return t; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(30); int v = -9; pthread_t t, t2;
  P("init 2", sem_init(&S, 0, 2)); P("getvalue", sem_getvalue(&S, &v)); printf("value %d\n", v); P("wait", sem_wait(&S)); P("trywait", sem_trywait(&S)); P("trywait empty", sem_trywait(&S)); sem_getvalue(&S, &v); printf("value %d\n", v);
  struct timespec ts = after(100), past = { 1, 0 }, bad = { 0, 1000000000 };
  P("timedwait", sem_timedwait(&S, &ts)); P("past", sem_timedwait(&S, &past)); P("bad nsec", sem_timedwait(&S, &bad)); P("post", sem_post(&S)); P("free with past", sem_timedwait(&S, &past)); sem_post(&S); sem_trywait(&S);
  sem_trywait(&S); pthread_create(&t, 0, poster, &S); ts = after(3000); P("posted while waiting", sem_timedwait(&S, &ts)); pthread_join(t, 0);
  P("destroy", sem_destroy(&S)); P("init too big", sem_init(&S, 0, (unsigned)SEM_VALUE_MAX + 1)); P("init max", sem_init(&S, 0, SEM_VALUE_MAX)); P("post at max", sem_post(&S)); sem_getvalue(&S, &v); printf("still max %d\n", v == SEM_VALUE_MAX); sem_destroy(&S);
  P("pshared", sem_init(&S, 1, 0)); P("post", sem_post(&S)); P("wait", sem_wait(&S));
  { struct sigaction sa = { .sa_handler = onsig }; sigaction(SIGUSR1, &sa, 0); mainth = pthread_self(); pthread_create(&t, 0, kicker, 0); P("interrupted wait", sem_wait(&S)); printf("handler ran %d\n", handled); pthread_join(t, 0); sem_trywait(&S);
    sa.sa_flags = SA_RESTART; sigaction(SIGUSR1, &sa, 0); pthread_create(&t, 0, kicker, 0); P("restarted wait", sem_wait(&S)); printf("handler ran %d\n", handled); pthread_join(t, 0); }
  sem_init(&full, 0, 0); sem_init(&empty, 0, 16); pthread_create(&t, 0, prod, 0); pthread_create(&t2, 0, cons, 0); pthread_join(t, 0); pthread_join(t2, 0); printf("sum %ld\n", sum);
  { pthread_t w[20]; sem_t z; sem_init(&z, 0, 0); for (int i = 0; i < 20; i++) pthread_create(&w[i], 0, waiter, &z); usleep(30000); sem_getvalue(&z, &v); printf("value with 20 waiting not above 0 %d\n", v <= 0); for (int i = 0; i < 20; i++) sem_post(&z); for (int i = 0; i < 20; i++) pthread_join(w[i], 0); sem_getvalue(&z, &v); printf("all 20 woke, value %d\n", v); }
  printf("== named\n"); sem_unlink("/orv-rt-sem");
  errno = 0; sem_t *n = sem_open("/orv-rt-sem", 0); printf("open missing %s\n", n == SEM_FAILED ? E() : "opened");
  n = sem_open("/orv-rt-sem", O_CREAT | O_EXCL, 0600, 3); printf("create %d\n", n != SEM_FAILED); sem_getvalue(n, &v); printf("value %d\n", v);
  errno = 0; sem_t *m = sem_open("/orv-rt-sem", O_CREAT | O_EXCL, 0600, 1); printf("exclusive again %s\n", m == SEM_FAILED ? E() : "opened");
  m = sem_open("/orv-rt-sem", O_CREAT, 0600, 9); sem_getvalue(m, &v); printf("same object %d value %d\n", m == n, v);
  P("wait", sem_wait(n)); sem_getvalue(m, &v); printf("seen by the other handle %d\n", v);
  P("close", sem_close(m)); P("still usable", sem_trywait(n)); P("unlink", sem_unlink("/orv-rt-sem")); P("usable after unlink", sem_post(n));
  m = sem_open("/orv-rt-sem", O_CREAT, 0600, 7); sem_getvalue(m, &v); printf("new one after unlink is distinct %d value %d\n", m != n, v); sem_close(m); sem_close(n); sem_unlink("/orv-rt-sem");
  P("unlink missing", sem_unlink("/orv-rt-sem"));
  { char longname[400]; longname[0] = '/'; for (int i = 1; i < 399; i++) longname[i] = 'a'; longname[399] = 0; errno = 0; sem_t *l = sem_open(longname, O_CREAT, 0600, 0); printf("long name %s\n", l == SEM_FAILED ? E() : "opened");
    errno = 0; l = sem_open("/orv-rt-big", O_CREAT, 0600, (unsigned)SEM_VALUE_MAX + 1); printf("value too big %s\n", l == SEM_FAILED ? E() : "opened"); }
  { n = sem_open("noslash-rt", O_CREAT, 0600, 0); printf("no slash %d\n", n != SEM_FAILED); sem_post(n); m = sem_open("/noslash-rt", 0); if (m != SEM_FAILED) { sem_getvalue(m, &v); printf("same as with slash %d\n", v); sem_close(m); } sem_close(n); sem_unlink("noslash-rt"); }
  return 0;
}
