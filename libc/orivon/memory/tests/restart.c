// build: fork
// limit: 60
// covers: f:mq_receive f:mq_send f:msgrcv f:semop
// A signal arrives while a queue or semaphore call waits: with SA_RESTART and without it.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <time.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t hits;
static void h(int s) { (void)s; hits++; }
static void handler(int flags) { struct sigaction a = {0}; a.sa_handler = h; a.sa_flags = flags; sigaction(SIGUSR1, &a, NULL); }
static const char *en(long r) { return r >= 0 ? "ok" : errno == EINTR ? "EINTR" : "other"; }

static sem_t *named;

// signals the parent after a moment, then gives it what it waits for
static void child(int which, mqd_t q, int mq, int sem) {
  fflush(stdout);
  if (fork()) return;
  usleep(200000); kill(getppid(), SIGUSR1); usleep(300000);
  if (which == 0) mq_send(q, "go", 3, 0);
  if (which == 1) { char b[64]; mq_receive(q, b, 64, NULL); }
  if (which == 2) { struct { long t; char d[4]; } m = {1, "go"}; msgsnd(mq, &m, 3, 0); }
  if (which == 4) sem_post(named);
  if (which == 3) { struct sembuf u = {0, 1, 0}; semop(sem, &u, 1); }
  _exit(0);
}

int main(void) {
  struct mq_attr a = {0, 1, 64, 0};
  mq_unlink("/restart");
  mqd_t q = mq_open("/restart", O_CREAT | O_RDWR, 0600, &a);
  int mq = msgget(IPC_PRIVATE, 0600), sem = semget(IPC_PRIVATE, 1, 0600);
  sem_unlink("/restart");
  named = sem_open("/restart", O_CREAT, 0600, 0);
  for (int restart = 0; restart < 2; restart++) {
    handler(restart ? SA_RESTART : 0);
    char b[64]; struct { long t; char d[4]; } m; struct sembuf down = {0, -1, 0};
    printf("SA_RESTART %d\n", restart);
    child(0, q, mq, sem); printf("mq_receive: %s\n", en(mq_receive(q, b, 64, NULL))); wait(NULL);
    while (mq_getattr(q, &a), a.mq_curmsgs) mq_receive(q, b, 64, NULL);
    mq_send(q, "full", 5, 0);
    child(1, q, mq, sem); printf("mq_send: %s\n", en(mq_send(q, "more", 5, 0))); wait(NULL);
    while (mq_getattr(q, &a), a.mq_curmsgs) mq_receive(q, b, 64, NULL);
    child(2, q, mq, sem); printf("msgrcv: %s\n", en(msgrcv(mq, &m, 4, 0, 0))); wait(NULL);
    msgrcv(mq, &m, 4, 0, IPC_NOWAIT);
    child(3, q, mq, sem); printf("semop: %s\n", en(semop(sem, &down, 1))); wait(NULL);
    semctl(sem, 0, SETVAL, 0);
    child(4, q, mq, sem); printf("sem_wait: %s\n", en(sem_wait(named))); wait(NULL);
    sem_trywait(named);
    struct timespec at; clock_gettime(CLOCK_REALTIME, &at); at.tv_sec += 10;
    child(0, q, mq, sem); printf("mq_timedreceive: %s\n", en(mq_timedreceive(q, b, 64, NULL, &at))); wait(NULL);
    while (mq_getattr(q, &a), a.mq_curmsgs) mq_receive(q, b, 64, NULL);
  }
  printf("handled: %d\n", (int)hits);
  msgctl(mq, IPC_RMID, NULL); semctl(sem, 0, IPC_RMID); mq_unlink("/restart"); sem_unlink("/restart");
  return 0;
}
