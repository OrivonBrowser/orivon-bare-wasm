// build: fork
// covers: f:ftok f:shmget f:shmat f:shmdt f:shmctl f:semget f:semop f:semtimedop f:semctl f:msgget f:msgsnd f:msgrcv f:msgctl
// System V shared memory, semaphores and message queues, and ftok.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
static const char *en(int e) { return e == 0 ? "0" : e == EINVAL ? "EINVAL" : e == ENOENT ? "ENOENT" : e == EEXIST ? "EEXIST" : e == ERANGE ? "ERANGE" : e == EAGAIN ? "EAGAIN" : e == EINTR ? "EINTR" : e == E2BIG ? "E2BIG" : e == ENOMSG ? "ENOMSG" : e == EIDRM ? "EIDRM" : e == EFBIG ? "EFBIG" : e == ENOSPC ? "ENOSPC" : e == EACCES ? "EACCES" : "other"; }
#define TRY(name, x) do { errno = 0; long r_ = (long)(x); printf("%s: %s\n", name, r_ == -1 ? en(errno) : "ok"); } while (0)
union semun { int val; struct semid_ds *buf; unsigned short *array; struct seminfo *info; };
struct msg { long type; char text[64]; };
static int status(pid_t p) { int s = -1; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 100 + WTERMSIG(s); }
static void onalrm(int s) { (void)s; }

int main(void) {
  int fd = open("ftok.tmp", O_CREAT | O_RDWR, 0600); close(fd);
  close(open("ftok2.tmp", O_CREAT | O_RDWR, 0600));
  key_t k = ftok("ftok.tmp", 'a');
  OK("ftok", k != -1 && k == ftok("./ftok.tmp", 'a'));
  OK("ftok differs by id", k != ftok("ftok.tmp", 'b'));
  OK("ftok differs by file", k != ftok("ftok2.tmp", 'a'));
  struct stat st; stat("ftok.tmp", &st);
  OK("ftok layout", ((k >> 24) & 0xff) == 'a' && (k & 0xffff) == (st.st_ino & 0xffff));
  TRY("ftok missing", ftok("no-such", 'a'));
  key_t base = (key_t)(0x52000000 | (getpid() & 0xffff) << 4);

  TRY("shmget missing", shmget(base, 100, 0));
  int id = shmget(base, 100000, IPC_CREAT | IPC_EXCL | 0600);
  OK("shmget", id >= 0);
  TRY("shmget excl", shmget(base, 100000, IPC_CREAT | IPC_EXCL | 0600));
  OK("shmget again same id", shmget(base, 100, 0) == id && shmget(base, 0, 0) == id);
  TRY("shmget bigger", shmget(base, 200000, 0));
  TRY("shmget size 0 new", shmget(base + 1, 0, IPC_CREAT | 0600));
  struct shmid_ds ds;
  TRY("stat", shmctl(id, IPC_STAT, &ds));
  OK("fields", ds.shm_segsz == 100000 && ds.shm_nattch == 0 && (ds.shm_perm.mode & 0777) == 0600 && ds.shm_cpid == getpid() && ds.shm_perm.uid == geteuid());
  char *m = shmat(id, NULL, 0);
  OK("attach", m != (void *)-1 && !m[0] && !m[99999]);
  shmctl(id, IPC_STAT, &ds); OK("nattch 1 and lpid", ds.shm_nattch == 1 && ds.shm_lpid == getpid() && ds.shm_atime > 0);
  strcpy(m, "parent");
  fflush(stdout); pid_t p = fork();
  if (!p) { int ok = !strcmp(m, "parent"); shmctl(id, IPC_STAT, &ds); ok = ok && ds.shm_nattch == 2; int i2 = shmget(base, 0, 0); char *c = shmat(i2, NULL, 0); ok = ok && c != (void *)-1 && !strcmp(c, "parent"); strcpy(c, "child"); shmdt(c); _exit(!ok); }
  OK("child inherits and attaches", status(p) == 0 && !strcmp(m, "child"));
  shmctl(id, IPC_STAT, &ds); OK("child exit detaches", ds.shm_nattch == 1);
  ds.shm_perm.mode = 0640; TRY("set", shmctl(id, IPC_SET, &ds)); shmctl(id, IPC_STAT, &ds); OK("mode set", (ds.shm_perm.mode & 0777) == 0640);
  TRY("remove", shmctl(id, IPC_RMID, NULL));
  OK("removed segment stays for the attached", !strcmp(m, "child"));
  TRY("shmget after remove", shmget(base, 0, 0));
  TRY("detach", shmdt(m));
  TRY("detach twice", shmdt(m));
  TRY("attach removed", shmat(id, NULL, 0));
  TRY("stat removed", shmctl(id, IPC_STAT, &ds));
  id = shmget(IPC_PRIVATE, 10, 0600);
  int id2 = shmget(IPC_PRIVATE, 10, 0600);
  OK("private keys differ", id >= 0 && id2 >= 0 && id != id2);
  TRY("bad cmd", shmctl(id, 999, &ds));
  shmctl(id, IPC_RMID, NULL); shmctl(id2, IPC_RMID, NULL);

  int s = semget(base, 3, IPC_CREAT | IPC_EXCL | 0600);
  OK("semget", s >= 0);
  TRY("semget excl", semget(base, 3, IPC_CREAT | IPC_EXCL | 0600));
  TRY("semget too many", semget(base, 4, 0));
  TRY("semget zero new", semget(base + 1, 0, IPC_CREAT | 0600));
  union semun u; unsigned short arr[3] = {1, 2, 3}, out[3] = {9, 9, 9};
  u.array = arr; TRY("setall", semctl(s, 0, SETALL, u));
  u.array = out; semctl(s, 0, GETALL, u); OK("getall", out[0] == 1 && out[1] == 2 && out[2] == 3);
  OK("getval", semctl(s, 2, GETVAL) == 3);
  u.val = 100000; TRY("setval range", semctl(s, 0, SETVAL, u));
  u.val = 0; TRY("setval", semctl(s, 0, SETVAL, u));
  struct sembuf down = {0, -1, IPC_NOWAIT};
  TRY("nowait", semop(s, &down, 1));
  struct sembuf both[2] = {{1, -1, 0}, {0, -1, IPC_NOWAIT}};
  TRY("atomic set", semop(s, both, 2));
  OK("atomic set changed nothing", semctl(s, 1, GETVAL) == 2);
  struct sembuf badnum = {7, 1, 0}; TRY("semop bad number", semop(s, &badnum, 1));
  TRY("semop zero ops", semop(s, &down, 0));
  struct timespec ts = {0, 30000000}; struct sembuf wd = {0, -1, 0};
  TRY("semtimedop expires", semtimedop(s, &wd, 1, &ts));
  struct sigaction sa = {0}; sa.sa_handler = onalrm; sigaction(SIGALRM, &sa, NULL);
  alarm(1); TRY("semop interrupted", semop(s, &wd, 1));
  fflush(stdout); p = fork();
  if (!p) { struct sembuf w = {0, -1, 0}; _exit(semop(s, &w, 1) ? 1 : 0); }
  for (int i = 0; i < 500 && semctl(s, 0, GETNCNT) != 1; i++) usleep(10000);
  OK("ncnt 1", semctl(s, 0, GETNCNT) == 1);
  struct sembuf up = {0, 1, 0}; semop(s, &up, 1);
  OK("waiter woken", status(p) == 0);
  OK("getpid is the last operator", semctl(s, 0, GETPID) == p);
  fflush(stdout); p = fork();
  if (!p) { struct sembuf w = {1, -2, SEM_UNDO}; semop(s, &w, 1); _exit(0); }
  status(p); OK("SEM_UNDO on exit", semctl(s, 1, GETVAL) == 2);
  u.val = 1; semctl(s, 0, SETVAL, u);
  fflush(stdout); p = fork();
  if (!p) { struct sembuf w = {0, 0, 0}; int r = semop(s, &w, 1); _exit(r ? 1 : 0); }
  usleep(100000); semop(s, &wd, 1); OK("wait for zero", status(p) == 0);
  fflush(stdout); p = fork();
  if (!p) { struct sembuf w = {0, -5, 0}; int r = semop(s, &w, 1); _exit(r == -1 && errno == EIDRM ? 0 : 1); }
  for (int i = 0; i < 500 && semctl(s, 0, GETNCNT) != 1; i++) usleep(10000);
  struct semid_ds sd; u.buf = &sd; TRY("sem stat", semctl(s, 0, IPC_STAT, u)); OK("nsems", sd.sem_nsems == 3 && sd.sem_otime > 0);
  TRY("sem remove", semctl(s, 0, IPC_RMID));
  OK("waiter gets EIDRM", status(p) == 0);
  TRY("semop removed", semop(s, &up, 1));

  int q = msgget(base, IPC_CREAT | IPC_EXCL | 0600);
  OK("msgget", q >= 0);
  TRY("msgget excl", msgget(base, IPC_CREAT | IPC_EXCL | 0600));
  struct msg a = {0, "x"}, b;
  TRY("type 0", msgsnd(q, &a, 2, 0));
  for (int i = 1; i <= 5; i++) { a.type = (i * 3) % 5 + 1; snprintf(a.text, sizeof a.text, "m%d", i); msgsnd(q, &a, strlen(a.text) + 1, 0); }
  struct msqid_ds md; msgctl(q, IPC_STAT, &md); OK("five queued, 15 bytes", md.msg_qnum == 5 && md.msg_lspid == getpid());
  // types queued: 4 2 5 3 1
  TRY("too big", msgrcv(q, &b, 1, 0, 0));
  ssize_t n = msgrcv(q, &b, 64, 3, 0); printf("type 3: %zd %ld %s\n", n, b.type, b.text);
  n = msgrcv(q, &b, 64, -2, 0); printf("lowest up to 2: %zd %ld %s\n", n, b.type, b.text);
  n = msgrcv(q, &b, 64, 4, MSG_EXCEPT); printf("except 4: %zd %ld %s\n", n, b.type, b.text);
  n = msgrcv(q, &b, 1, 0, MSG_NOERROR); printf("first truncated: %zd %ld %c\n", n, b.type, b.text[0]);
  n = msgrcv(q, &b, 64, 0, 0); printf("first: %zd %ld %s\n", n, b.type, b.text);
  TRY("empty nowait", msgrcv(q, &b, 64, 0, IPC_NOWAIT));
  fflush(stdout); p = fork();
  if (!p) { struct msg c; _exit(msgrcv(q, &c, 64, 9, 0) == 3 && !strcmp(c.text, "hi") ? 0 : 1); }
  usleep(50000); a.type = 8; strcpy(a.text, "no"); msgsnd(q, &a, 3, 0); a.type = 9; strcpy(a.text, "hi"); msgsnd(q, &a, 3, 0);
  OK("blocked receiver by type", status(p) == 0);
  msgrcv(q, &b, 64, 8, 0);
  msgctl(q, IPC_STAT, &md); md.msg_qbytes = 4; TRY("lower qbytes", msgctl(q, IPC_SET, &md));
  a.type = 1; TRY("first fits", msgsnd(q, &a, 3, IPC_NOWAIT)); TRY("full nowait", msgsnd(q, &a, 3, IPC_NOWAIT));
  fflush(stdout); p = fork();
  if (!p) { struct msg c = {2, "w"}; int r = msgsnd(q, &c, 3, 0); _exit(r == -1 && errno == EIDRM ? 0 : 1); }
  usleep(100000); TRY("msg remove", msgctl(q, IPC_RMID, NULL));
  OK("blocked sender gets EIDRM", status(p) == 0);
  TRY("send removed", msgsnd(q, &a, 3, 0));
  unlink("ftok.tmp"); unlink("ftok2.tmp");
  return 0;
}
