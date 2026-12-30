// build: fork
// What older programs and headers ask of <errno.h> and <limits.h>: their own `extern int errno;` compiles and names the
// same errno, and PIPE_BUF is there.
// covers: f:close
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

extern int errno;

static void *thread(void *out) {
	errno = 0;
	if (close(-1)) *(int *)out = errno == EBADF;
	return 0;
}

int main(void) {
	int *mine = &errno, other = 0;
	pthread_t t;
	errno = 0;
	if (close(-1)) printf("closed badly: %s\n", errno == EBADF ? "EBADF" : "other");
	errno = ERANGE;
	pthread_create(&t, 0, thread, &other);
	pthread_join(t, 0);
	printf("thread's own %d, mine kept %d, same place %d\n", other, errno == ERANGE, mine == &errno);
	printf("PIPE_BUF %d\n", PIPE_BUF);
	return 0;
}
