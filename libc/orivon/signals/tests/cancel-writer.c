// A writer-preferring lock whose waiting writer is cancelled (asynchronously) lets new readers in again.
// covers: f:pthread_cancel
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static pthread_rwlock_t lock;

static void *writer(void *arg) {
	pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, 0);
	pthread_rwlock_wrlock(&lock);
	pthread_rwlock_unlock(&lock);
	return 0;
}

static void *reader(void *arg) {
	struct timespec until;
	clock_gettime(CLOCK_REALTIME, &until);
	until.tv_sec += 2;
	int r = pthread_rwlock_timedrdlock(&lock, &until);
	if (!r) pthread_rwlock_unlock(&lock);
	return (void *)(long)r;
}

int main(void) {
	pthread_rwlockattr_t attr;
	pthread_rwlockattr_init(&attr);
	pthread_rwlockattr_setkind_np(&attr, PTHREAD_RWLOCK_PREFER_WRITER_NONRECURSIVE_NP);
	pthread_rwlock_init(&lock, &attr);
	pthread_rwlock_rdlock(&lock);
	pthread_t w, r;
	void *result;
	pthread_create(&w, 0, writer, 0);
	usleep(200000);
	printf("cancel %d\n", pthread_cancel(w));
	pthread_join(w, &result);
	printf("writer cancelled %d\n", result == PTHREAD_CANCELED);
	pthread_create(&r, 0, reader, 0);
	pthread_join(r, &result);
	printf("a new reader %s\n", result == 0 ? "gets the lock" : (long)result == ETIMEDOUT ? "waits for ever" : "fails");
	return 0;
}
