// The two reader or writer preferences of a read-write lock, and a mutex attribute's priority ceiling.
// covers: f:pthread_mutex_lock f:pthread_mutex_unlock f:pthread_mutexattr_setprioceiling f:pthread_rwlock_unlock
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static pthread_rwlock_t fixed = PTHREAD_RWLOCK_WRITER_NONRECURSIVE_INITIALIZER_NP;
static pthread_rwlock_t *lock;
static int wrote;
static int writer_tid, reader_tid, read_done;

// Until the thread has done its part or sleeps on the lock, as /proc tells it: how long that takes is the computer's affair.
static void settled(const int *tid, const int *done)
{
	int seen;
	while (!(seen = __atomic_load_n(tid, __ATOMIC_SEQ_CST))) usleep(1000);
	char path[64], line[512];
	snprintf(path, sizeof path, "/proc/self/task/%d/stat", seen);
	while (!done || !__atomic_load_n(done, __ATOMIC_SEQ_CST)) {
		FILE *file = fopen(path, "r");
		if (!file) return;
		char *got = fgets(line, sizeof line, file);
		fclose(file);
		char *name_end = got ? strrchr(line, ')') : 0;
		if (name_end && name_end[2] == 'S') return;
		usleep(1000);
	}
}

static void *writer (void *timed)
{
	int r;
	__atomic_store_n(&writer_tid, (int)syscall(SYS_gettid), __ATOMIC_SEQ_CST);
	if (timed) {
		struct timespec at;
		clock_gettime(CLOCK_REALTIME, &at);
		at.tv_sec += 3;
		r = pthread_rwlock_timedwrlock(lock, &at);
		printf("  writer gives up: %s\n", r == ETIMEDOUT ? "ETIMEDOUT" : "other");
	} else {
		r = pthread_rwlock_wrlock(lock);
		wrote = 1;
	}
	if (!r) pthread_rwlock_unlock(lock);
	return 0;
}
static void *reader (void *unused)
{
	__atomic_store_n(&reader_tid, (int)syscall(SYS_gettid), __ATOMIC_SEQ_CST);
	int r = pthread_rwlock_rdlock(lock);
	read_done = wrote ? 2 : 1;
	if (!r) pthread_rwlock_unlock(lock);
	return 0;
}
static void trial (const char *name, pthread_rwlock_t *rw, int timed)
{
	pthread_t w, r;
	lock = rw; wrote = 0; read_done = 0; writer_tid = 0; reader_tid = 0;
	printf("%s\n", name);
	pthread_rwlock_rdlock(rw);
	pthread_create(&w, 0, writer, timed ? "" : 0);
	settled(&writer_tid, 0);
	int t = pthread_rwlock_tryrdlock(rw);
	printf("  tryrdlock beside a waiting writer: %s\n", t == 0 ? "taken" : t == EBUSY ? "EBUSY" : "other");
	if (!t) pthread_rwlock_unlock(rw);
	pthread_create(&r, 0, reader, 0);
	settled(&reader_tid, &read_done);
	printf("  a second reader has read: %s\n", read_done ? "yes" : "no");
	if (timed) {
		pthread_join(w, 0);
		pthread_join(r, 0);
		printf("  and after the writer gave up: %s\n", read_done ? "yes" : "no");
		pthread_rwlock_unlock(rw);
	} else {
		pthread_rwlock_unlock(rw);
		pthread_join(w, 0);
		pthread_join(r, 0);
		printf("  wrote %d, second reader %s the writer\n", wrote, read_done == 2 ? "after" : "before");
	}
}
int main (void)
{
	int kinds[] = { PTHREAD_RWLOCK_PREFER_READER_NP, PTHREAD_RWLOCK_PREFER_WRITER_NP, PTHREAD_RWLOCK_PREFER_WRITER_NONRECURSIVE_NP };
	pthread_rwlockattr_t a;
	int k = -1;
	pthread_rwlockattr_init(&a);
	pthread_rwlockattr_getkind_np(&a, &k);
	printf("default kind %d, DEFAULT_NP %d\n", k, PTHREAD_RWLOCK_DEFAULT_NP);
	printf("set 3: %s\n", pthread_rwlockattr_setkind_np(&a, 3) == EINVAL ? "EINVAL" : "other");
	for (int i = 0; i < 3; i++) {
		pthread_rwlock_t rw;
		char name[32];
		pthread_rwlockattr_setkind_np(&a, kinds[i]);
		pthread_rwlockattr_getkind_np(&a, &k);
		pthread_rwlock_init(&rw, &a);
		snprintf(name, sizeof name, "kind %d", k);
		trial(name, &rw, 0);
		pthread_rwlock_destroy(&rw);
	}
	trial("static writer initializer", &fixed, 0);
	trial("writer with a deadline", &fixed, 1);

	pthread_mutexattr_t m;
	int c = -1;
	pthread_mutexattr_init(&m);
	int got = pthread_mutexattr_getprioceiling(&m, &c);
	printf("ceiling get %d, %d\n", got, c);
	printf("set 0: %d, set 100: %d\n", pthread_mutexattr_setprioceiling(&m, 0) == EINVAL, pthread_mutexattr_setprioceiling(&m, 100) == EINVAL);
	int set = pthread_mutexattr_setprioceiling(&m, 30);
	pthread_mutexattr_getprioceiling(&m, &c);
	printf("set 30: %d, reads %d\n", set, c);
	pthread_mutex_t mx;
	pthread_mutex_init(&mx, &m);
	printf("lock %d unlock %d\n", pthread_mutex_lock(&mx), pthread_mutex_unlock(&mx));
	return 0;
}
