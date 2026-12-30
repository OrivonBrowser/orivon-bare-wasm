/* What glibc's <pthread.h> has beyond POSIX. Included by <pthread.h>. */
#if defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
enum {
	PTHREAD_MUTEX_TIMED_NP,
	PTHREAD_MUTEX_RECURSIVE_NP,
	PTHREAD_MUTEX_ERRORCHECK_NP,
	/* A mutex that spins before it sleeps: every one does here. */
	PTHREAD_MUTEX_ADAPTIVE_NP = PTHREAD_MUTEX_TIMED_NP
};
#endif
#ifdef _GNU_SOURCE
enum {
	PTHREAD_MUTEX_FAST_NP = PTHREAD_MUTEX_TIMED_NP,
	PTHREAD_MUTEX_STALLED_NP = PTHREAD_MUTEX_STALLED,
	PTHREAD_MUTEX_ROBUST_NP = PTHREAD_MUTEX_ROBUST
};
#define PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP {{{1}}}
#define PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP {{{2}}}
#define PTHREAD_ADAPTIVE_MUTEX_INITIALIZER_NP {{{0}}}

int pthread_mutex_clocklock(pthread_mutex_t *__restrict, clockid_t, const struct timespec *__restrict);
int pthread_rwlock_clockrdlock(pthread_rwlock_t *__restrict, clockid_t, const struct timespec *__restrict);
int pthread_rwlock_clockwrlock(pthread_rwlock_t *__restrict, clockid_t, const struct timespec *__restrict);
int pthread_clockjoin_np(pthread_t, void **, clockid_t, const struct timespec *);
int pthread_yield(void);
int pthread_mutex_consistent_np(pthread_mutex_t *);
int pthread_mutexattr_getrobust_np(const pthread_mutexattr_t *, int *);
int pthread_mutexattr_setrobust_np(pthread_mutexattr_t *, int);
#define pthread_cleanup_push_defer_np(f, x) do { int __was; struct __ptcb __cb; \
	pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, &__was); _pthread_cleanup_push(&__cb, f, x);
#define pthread_cleanup_pop_restore_np(r) _pthread_cleanup_pop(&__cb, (r)); pthread_setcanceltype(__was, 0); } while(0)
#endif
