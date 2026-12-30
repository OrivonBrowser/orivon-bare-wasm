// build: fork
// covers: f:ftok f:getgid f:getpid f:getuid f:semctl f:semget f:semop f:semtimedop
#include "common.h"
#include <sys/ipc.h>
#include <sys/sem.h>

union arg { int val; struct semid_ds *buf; unsigned short *array; struct seminfo *info; };

static int op(int id, int num, int by, int flags)
{
	struct sembuf b = {num, by, flags};
	return semop(id, &b, 1);
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	key_t key = ftok("/", 7);
	say("ftok", key == -1 ? -1 : 1);
	say("ftok absent", ftok("/no-such", 7));
	int old = semget(key, 0, 0);
	if (old >= 0) semctl(old, 0, IPC_RMID);
	say("get absent", semget(key, 3, 0600));
	say("get none", semget(key, 0, IPC_CREAT | 0600));
	int id = semget(key, 3, IPC_CREAT | IPC_EXCL | 0600);
	say("create", id >= 0);
	say("create again", semget(key, 3, IPC_CREAT | IPC_EXCL | 0600));
	say("same", semget(key, 3, 0) == id);
	say("too many", semget(key, 4, 0));
	struct semid_ds ds;
	union arg a = {.buf = &ds};
	say("stat", semctl(id, 0, IPC_STAT, a));
	printf("nsems %lu mode %o mine %d otime %ld ctime %d\n", (unsigned long)ds.sem_nsems, ds.sem_perm.mode & 0777, ds.sem_perm.uid == getuid() && ds.sem_perm.cgid == getgid(), (long)ds.sem_otime, ds.sem_ctime > 0);
	unsigned short values[3] = {1, 2, 0}, got[3];
	a.array = values;
	say("setall", semctl(id, 0, SETALL, a));
	a.array = got;
	say("getall", semctl(id, 0, GETALL, a));
	printf("values %d %d %d\n", got[0], got[1], got[2]);
	a.val = 40000;
	say("setval too big", semctl(id, 0, SETVAL, a));
	say("bad num", semctl(id, 3, GETVAL));
	say("bad id", semctl(12345678, 0, GETVAL));
	struct sembuf group[2] = {{0, -1, IPC_NOWAIT}, {2, -1, IPC_NOWAIT}};
	say("group blocked", semop(id, group, 2));
	say("first untouched", semctl(id, 0, GETVAL));
	struct sembuf in_order[2] = {{2, 1, 0}, {2, -1, IPC_NOWAIT}};
	say("in order", semop(id, in_order, 2));
	say("pid", semctl(id, 2, GETPID) == getpid());
	say("no ops", semop(id, group, 0));
	say("out of set", op(id, 3, 1, 0));
	struct timespec short_time = {0, 30000000}, bad = {0, 2000000000};
	struct sembuf take = {2, -1, 0};
	say("timed", semtimedop(id, &take, 1, &short_time));
	say("bad time", semtimedop(id, &take, 1, &bad));

	/* A child waits; the parent sees it counted, then lets it go. */
	pid_t p = fork();
	if (p == 0) {
		say("child takes", op(id, 2, -1, 0));
		_exit(0);
	}
	while (semctl(id, 2, GETNCNT) != 1) usleep(5000);
	say("ncnt", semctl(id, 2, GETNCNT));
	long posted = op(id, 2, 1, 0);
	waitpid(p, 0, 0);
	say("post", posted);
	p = fork();
	if (p == 0) {
		say("child waits for zero", op(id, 0, 0, 0));
		_exit(0);
	}
	while (semctl(id, 0, GETZCNT) != 1) usleep(5000);
	say("zcnt", semctl(id, 0, GETZCNT));
	a.val = 0;
	long set = semctl(id, 0, SETVAL, a);
	waitpid(p, 0, 0);
	say("setval", set);
	say("zcnt after", semctl(id, 0, GETZCNT));

	/* What was taken with SEM_UNDO comes back when the taker ends, however it ends. */
	p = fork();
	if (p == 0) {
		op(id, 1, -2, SEM_UNDO);
		printf("child left %d\n", semctl(id, 1, GETVAL));
		_exit(0);
	}
	waitpid(p, 0, 0);
	say("undone", semctl(id, 1, GETVAL));
	p = fork();
	if (p == 0) {
		op(id, 1, -1, SEM_UNDO);
		kill(getpid(), SIGKILL);
	}
	waitpid(p, 0, 0);
	say("undone after kill", semctl(id, 1, GETVAL));
	p = fork();
	if (p == 0) {
		op(id, 1, 3, SEM_UNDO);
		op(id, 1, -5, 0);
		_exit(0);
	}
	waitpid(p, 0, 0);
	say("undo stops at zero", semctl(id, 1, GETVAL));

	/* The signal is sent once the wait is there to be interrupted. */
	catch_alarm();
	p = fork();
	if (p == 0) {
		while (semctl(id, 2, GETNCNT) != 1) usleep(5000);
		kill(getppid(), SIGALRM);
		_exit(0);
	}
	say("interrupted", op(id, 2, -1, 0));
	waitpid(p, 0, 0);

	p = fork();
	if (p == 0) {
		say("waiter", op(id, 2, -1, 0));
		_exit(0);
	}
	while (semctl(id, 2, GETNCNT) != 1) usleep(5000);
	int removed = semctl(id, 0, IPC_RMID);
	waitpid(p, 0, 0);
	say("rmid", removed);
	say("gone", op(id, 2, 1, 0));

	id = semget(IPC_PRIVATE, 1, 0400);
	say("private", id >= 0);
	say("read only get", semctl(id, 0, GETVAL));
	say("read only post", op(id, 0, 1, 0));
	say("read only zero", op(id, 0, 0, 0));
	a.buf = &ds;
	semctl(id, 0, IPC_STAT, a);
	ds.sem_perm.mode = 0600;
	say("set mode", semctl(id, 0, IPC_SET, a));
	say("post now", op(id, 0, 1, 0));
	struct seminfo info;
	a.info = &info;
	say("info", semctl(0, 0, IPC_INFO, a) >= 0);
	printf("semmsl %d semopm %d semvmx %d\n", info.semmsl, info.semopm, info.semvmx);
	say("sem info", semctl(0, 0, SEM_INFO, a) >= 0);
	printf("sets at least one %d\n", info.semusz >= 1);
	semctl(id, 0, IPC_RMID);
	return 0;
}
