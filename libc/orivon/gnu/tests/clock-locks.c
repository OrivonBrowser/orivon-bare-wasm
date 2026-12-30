// The waits that take a clock: pthread_mutex_clocklock, the two of read-write locks, pthread_clockjoin_np, sem_clockwait and
// pthread_cond_clockwait, by both clocks; GNU's static initialisers; and what each refuses.
// flags: -pthread
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static struct timespec in(clockid_t clock, int ms)
{
	struct timespec t;
	clock_gettime(clock, &t);
	t.tv_sec += ms / 1000;
	t.tv_nsec += ms % 1000 * 1000000L;
	while (t.tv_nsec >= 1000000000L) t.tv_nsec -= 1000000000L, t.tv_sec++;
	return t;
}

static long since(struct timespec from)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (t.tv_sec - from.tv_sec) * 1000 + (t.tv_nsec - from.tv_nsec) / 1000000;
}

static const char *waited(struct timespec from)
{
	long ms = since(from);
	return ms < 45 ? "too short" : ms > 5000 ? "too long" : "waited";
}

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static sem_t sem;

static void *hold(void *how)
{
	int kind = (int)(long)how;
	if (kind == 0) pthread_mutex_lock(&m);
	if (kind == 1) pthread_rwlock_wrlock(&rw);
	sem_post(&sem);
	usleep(120000);
	if (kind == 0) pthread_mutex_unlock(&m);
	if (kind == 1) pthread_rwlock_unlock(&rw);
	return (void *)7;
}

static void *lend(void *unused)
{
	usleep(60000);
	sem_post(&sem);
	return 0;
}

int main(void)
{
	clockid_t clocks[] = { CLOCK_REALTIME, CLOCK_MONOTONIC };
	struct timespec bad = { 0, 1000000000L }, past = { 0, 0 };
	sem_init(&sem, 0, 0);
	for (int i = 0; i < 2; i++) {
		clockid_t c = clocks[i];
		struct timespec t, from;
		pthread_t th;
		void *result = 0;
		printf("clock %d\n", i);
		t = in(c, 50);
		printf("free mutex %d", pthread_mutex_clocklock(&m, c, &t));
		pthread_mutex_unlock(&m);
		printf(" past %d", pthread_mutex_clocklock(&m, c, &past));
		pthread_mutex_unlock(&m);
		printf(" bad time, free %d\n", pthread_mutex_clocklock(&m, c, &bad));
		pthread_mutex_unlock(&m);
		pthread_create(&th, 0, hold, 0);
		sem_wait(&sem);
		clock_gettime(CLOCK_MONOTONIC, &from);
		t = in(c, 50);
		int r = pthread_mutex_clocklock(&m, c, &t);
		printf("held mutex %s %s\n", strerrorname_np(r), waited(from));
		r = pthread_mutex_clocklock(&m, c, &past);
		printf("held, past %s bad %s\n", strerrorname_np(r), strerrorname_np(pthread_mutex_clocklock(&m, c, &bad)));
		t = in(c, 4000);
		printf("held, long enough %d\n", pthread_mutex_clocklock(&m, c, &t));
		pthread_mutex_unlock(&m);
		t = in(c, 4000);
		printf("join %d", pthread_clockjoin_np(th, &result, c, &t));
		printf(" %ld\n", (long)result);

		t = in(c, 50);
		printf("free rwlock rd %d", pthread_rwlock_clockrdlock(&rw, c, &t));
		pthread_rwlock_unlock(&rw);
		printf(" wr %d", pthread_rwlock_clockwrlock(&rw, c, &t));
		pthread_rwlock_unlock(&rw);
		r = pthread_rwlock_clockrdlock(&rw, c, &bad);
		printf(" bad rd %s wr %s\n", strerrorname_np(r), strerrorname_np(pthread_rwlock_clockwrlock(&rw, c, &bad)));
		pthread_create(&th, 0, hold, (void *)1);
		sem_wait(&sem);
		clock_gettime(CLOCK_MONOTONIC, &from);
		t = in(c, 50);
		r = pthread_rwlock_clockrdlock(&rw, c, &t);
		printf("held rd %s %s", strerrorname_np(r), waited(from));
		printf(" wr %s\n", strerrorname_np(pthread_rwlock_clockwrlock(&rw, c, &past)));
		clock_gettime(CLOCK_MONOTONIC, &from);
		pthread_t sleeper;
		pthread_create(&sleeper, 0, hold, (void *)2);
		sem_wait(&sem);
		t = in(c, 50);
		r = pthread_clockjoin_np(sleeper, &result, c, &t);
		printf("join too early %s %s\n", strerrorname_np(r), waited(from));
		printf("join %d %d\n", pthread_join(th, 0), pthread_join(sleeper, 0));

		sem_post(&sem);
		t = in(c, 50);
		printf("sem %d", sem_clockwait(&sem, c, &t));
		clock_gettime(CLOCK_MONOTONIC, &from);
		t = in(c, 50);
		errno = 0;
		r = sem_clockwait(&sem, c, &t);
		printf(" empty %d %s %s", r, strerrorname_np(errno), waited(from));
		errno = 0;
		r = sem_clockwait(&sem, c, &bad);
		printf(" bad %d %s\n", r, strerrorname_np(errno));
		pthread_create(&th, 0, lend, 0);
		t = in(c, 4000);
		printf("sem posted meanwhile %d\n", sem_clockwait(&sem, c, &t));
		pthread_join(th, 0);

		char name[32];
		snprintf(name, sizeof name, "/clock-%d-%d", (int)getpid(), i);
		sem_t *named = sem_open(name, O_CREAT | O_EXCL, 0600, 1);
		sem_unlink(name);
		t = in(c, 50);
		printf("named %d", sem_clockwait(named, c, &t));
		clock_gettime(CLOCK_MONOTONIC, &from);
		t = in(c, 50);
		errno = 0;
		r = sem_clockwait(named, c, &t);
		printf(" empty %d %s %s\n", r, strerrorname_np(errno), waited(from));
		sem_close(named);

		pthread_mutex_lock(&m);
		clock_gettime(CLOCK_MONOTONIC, &from);
		t = in(c, 50);
		do r = pthread_cond_clockwait(&cond, &m, c, &t); while (!r);
		printf("cond %s %s\n", strerrorname_np(r), waited(from));
		pthread_mutex_unlock(&m);
	}
	struct timespec t = in(CLOCK_REALTIME, 50);
	clockid_t other = CLOCK_PROCESS_CPUTIME_ID;
	printf("another clock: mutex %s", strerrorname_np(pthread_mutex_clocklock(&m, other, &t)));
	printf(" rd %s", strerrorname_np(pthread_rwlock_clockrdlock(&rw, other, &t)));
	printf(" wr %s cond", strerrorname_np(pthread_rwlock_clockwrlock(&rw, other, &t)));
	pthread_mutex_lock(&m);
	printf(" %s", strerrorname_np(pthread_cond_clockwait(&cond, &m, other, &t)));
	pthread_mutex_unlock(&m);
	errno = 0;
	int r = sem_clockwait(&sem, other, &t);
	printf(" sem %d %s\n", r, strerrorname_np(errno));

	pthread_mutex_t recursive = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP, checked = PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP,
		adaptive = PTHREAD_ADAPTIVE_MUTEX_INITIALIZER_NP;
	int a[4];
	a[0] = pthread_mutex_lock(&recursive), a[1] = pthread_mutex_lock(&recursive), a[2] = pthread_mutex_unlock(&recursive), a[3] = pthread_mutex_unlock(&recursive);
	printf("recursive %d %d %d %d %s\n", a[0], a[1], a[2], a[3], strerrorname_np(pthread_mutex_unlock(&recursive)));
	a[0] = pthread_mutex_lock(&checked), a[1] = pthread_mutex_lock(&checked), a[2] = pthread_mutex_clocklock(&checked, CLOCK_MONOTONIC, &t), a[3] = pthread_mutex_unlock(&checked);
	printf("checked %d %s %s %d %s\n", a[0], strerrorname_np(a[1]), strerrorname_np(a[2]), a[3], strerrorname_np(pthread_mutex_unlock(&checked)));
	a[0] = pthread_mutex_lock(&adaptive), a[1] = pthread_mutex_trylock(&adaptive), a[2] = pthread_mutex_unlock(&adaptive);
	printf("adaptive %d %s %d\n", a[0], strerrorname_np(a[1]), a[2]);
	pthread_mutexattr_t attr;
	int kinds[] = { PTHREAD_MUTEX_RECURSIVE_NP, PTHREAD_MUTEX_ERRORCHECK_NP, PTHREAD_MUTEX_ADAPTIVE_NP, PTHREAD_MUTEX_TIMED_NP, PTHREAD_MUTEX_FAST_NP };
	pthread_mutexattr_init(&attr);
	for (int i = 0; i < 5; i++) printf("%d ", pthread_mutexattr_settype(&attr, kinds[i]));
	int robust = 5;
	printf("robust %d", pthread_mutexattr_setrobust_np(&attr, PTHREAD_MUTEX_ROBUST_NP));
	int got = pthread_mutexattr_getrobust_np(&attr, &robust);
	printf(" %d %d\n", got, robust == PTHREAD_MUTEX_ROBUST_NP);
	printf("yield %d\n", pthread_yield());
	pthread_cleanup_push_defer_np((void (*)(void *))puts, "cleaned up");
	int was;
	pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, &was);
	printf("deferred %d\n", was == PTHREAD_CANCEL_DEFERRED);
	pthread_cleanup_pop_restore_np(1);
	return 0;
}
