// build: eh
// flags: -pthread
// covers: f:ftruncate f:posix_spawn
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
extern char **environ;
struct all { pthread_mutex_t lock; pthread_cond_t cond; sem_t ready; atomic_int hits; int plain, grown; };
static struct all *s;
static void *work(void *arg) {
  for (int i = 0; i < 5000; i++) { atomic_fetch_add(&s->hits, 1); pthread_mutex_lock(&s->lock); s->plain++; pthread_mutex_unlock(&s->lock); }
  return arg;
}
static void *map(const char *name, size_t size, int flags) {
  int fd = shm_open(name, O_RDWR | flags, 0600);
  if (fd < 0) return MAP_FAILED;
  if (flags & O_CREAT) ftruncate(fd, size);
  void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  close(fd);
  return p;
}
static void threads(void) { pthread_t t[2]; for (int i = 0; i < 2; i++) pthread_create(&t[i], NULL, work, NULL); for (int i = 0; i < 2; i++) pthread_join(t[i], NULL); }
int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IONBF, 0);
  if (argc > 1) {
    s = map("/orivon-spawned", sizeof *s, 0);
    atomic_int *big = map("/orivon-big", 8 << 20, O_CREAT);
    atomic_store(&big[(8 << 20) / 4 - 1], 41);
    s->grown = 1;
    sem_post(&s->ready);
    threads();
    pthread_mutex_lock(&s->lock); while (s->grown != 2) pthread_cond_wait(&s->cond, &s->lock); pthread_mutex_unlock(&s->lock);
    SAY(atomic_load(&big[(8 << 20) / 4 - 1]));
    return 0;
  }
  shm_unlink("/orivon-spawned"); shm_unlink("/orivon-big");
  s = map("/orivon-spawned", sizeof *s, O_CREAT | O_EXCL);
  SAY(s != MAP_FAILED);
  pthread_mutexattr_t ma; pthread_mutexattr_init(&ma); pthread_mutexattr_setpshared(&ma, 1); pthread_mutex_init(&s->lock, &ma);
  pthread_condattr_t ca; pthread_condattr_init(&ca); pthread_condattr_setpshared(&ca, 1); pthread_cond_init(&s->cond, &ca);
  sem_init(&s->ready, 1, 0);
  pid_t child; char *args[] = { argv[0], "child", NULL };
  SAY(posix_spawn(&child, "/proc/self/exe", NULL, NULL, args, environ));
  sem_wait(&s->ready);
  atomic_int *big = map("/orivon-big", 8 << 20, 0);
  SAY(big != MAP_FAILED);
  SAY(atomic_fetch_add(&big[(8 << 20) / 4 - 1], 1));
  threads();
  pthread_mutex_lock(&s->lock); s->grown = 2; pthread_cond_broadcast(&s->cond); pthread_mutex_unlock(&s->lock);
  int status; waitpid(child, &status, 0);
  SAY(status); SAY(atomic_load(&s->hits)); SAY(s->plain);
  shm_unlink("/orivon-spawned"); shm_unlink("/orivon-big");
  return 0;
}
