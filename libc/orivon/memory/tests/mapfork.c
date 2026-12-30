// build: fork
// covers: o:MAP_SHARED o:57
// Mappings across fork, exec and threads: shared stays shared, private is copied.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
struct sh { sem_t go, back; int v; char msg[64]; atomic_int count; };
static int status(pid_t p) { int s = -1; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 100 + WTERMSIG(s); }

int main(int argc, char **argv) {
  long P = sysconf(_SC_PAGESIZE);
  if (argc > 1) {
    int fd = open(argv[2], O_RDWR);
    struct sh *s = mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (s == MAP_FAILED) return 2;
    if (sem_wait(&s->go)) return 3;
    int saw = !strcmp(s->msg, "from parent");
    strcpy(s->msg, "from exec child"); sem_post(&s->back);
    return saw ? 0 : 4;
  }
  struct sh *a = mmap(NULL, sizeof *a, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  int *priv = mmap(NULL, P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  OK("maps", a != MAP_FAILED && priv != MAP_FAILED);
  sem_init(&a->go, 1, 0); sem_init(&a->back, 1, 0);
  priv[0] = 1; fflush(stdout);
  pid_t p = fork();
  if (p == 0) { sem_wait(&a->go); int saw = a->v == 42 && priv[0] == 1; priv[0] = 2; a->v = 43; sem_post(&a->back); _exit(saw ? 0 : 1); }
  priv[0] = 3; a->v = 42; sem_post(&a->go); sem_wait(&a->back);
  OK("child saw shared, not private change", status(p) == 0);
  OK("parent saw child shared", a->v == 43);
  OK("parent private untouched", priv[0] == 3);

  atomic_store(&a->count, 0); fflush(stdout);
  pid_t kids[4];
  for (int i = 0; i < 4; i++) { kids[i] = fork(); if (!kids[i]) { for (int j = 0; j < 20000; j++) atomic_fetch_add(&a->count, 1); _exit(0); } }
  for (int i = 0; i < 4; i++) status(kids[i]);
  OK("4 children add atomically", a->count == 80000);

  int fd = open("mapfork.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  ftruncate(fd, P);
  struct sh *f = mmap(NULL, sizeof *f, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  OK("file map", f != MAP_FAILED);
  sem_init(&f->go, 1, 0); sem_init(&f->back, 1, 0);
  fflush(stdout);
  p = fork();
  if (p == 0) { execl("/proc/self/exe", argv[0], "child", "mapfork.tmp", (char *)0); execv(argv[0], (char *[]){argv[0], "child", "mapfork.tmp", 0}); _exit(9); }
  strcpy(f->msg, "from parent"); sem_post(&f->go);
  sem_wait(&f->back);
  OK("exec child shares file map", !strcmp(f->msg, "from exec child"));
  OK("exec child status", status(p) == 0);
  char got[sizeof(struct sh)]; OK("file has it", pread(fd, got, sizeof got, 0) == (long)sizeof got && !strcmp(((struct sh *)got)->msg, "from exec child"));

  // Private file map is copied by fork; the child's writes stay its own.
  char *pf = mmap(NULL, P, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
  pf[200] = 'p'; fflush(stdout);
  p = fork();
  if (!p) { int saw = pf[200] == 'p'; pf[200] = 'c'; _exit(saw ? 0 : 1); }
  OK("private file map in child", status(p) == 0 && pf[200] == 'p');

  // Unmap in the child leaves the parent's mapping.
  fflush(stdout); p = fork();
  if (!p) { munmap(a, sizeof *a); _exit(0); }
  status(p); a->v = 50; OK("child unmap leaves parent", a->v == 50);
  unlink("mapfork.tmp");
  return 0;
}
