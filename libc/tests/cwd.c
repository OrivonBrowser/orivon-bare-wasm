#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#include "check.h"

#define THREADS 4
#define ROUNDS 3000
static const char *names[THREADS] = { "a", "bbbbbbbbbbbbbbbbbbbbbbbb", "cccccccccccc", "dddddddddddddddddddddddddddddddddddd" };
static int wrong[THREADS];

static void *look(void *arg)
{
	int me = (int)(long)arg;
	struct stat st;
	for (int i = 0; i < ROUNDS; i++)
		if (stat(names[me], &st) != 0 || st.st_size != me + 1)
			wrong[me]++;
	return 0;
}

int main(void)
{
	pthread_t t[THREADS];
	int total = 0;

	mkdir("sub", 0755);
	CHECK(chdir("sub") == 0, "chdir");
	for (int i = 0; i < THREADS; i++) {
		int fd = open(names[i], O_CREAT | O_WRONLY | O_TRUNC, 0644);
		write(fd, "xxxx", i + 1);
		close(fd);
	}
	for (long i = 0; i < THREADS; i++) pthread_create(&t[i], 0, look, (void *)i);
	for (int i = 0; i < THREADS; i++) { pthread_join(t[i], 0); total += wrong[i]; }
	printf("wrong answers: %d of %d\n", total, THREADS * ROUNDS);
	CHECK(total == 0, "each thread reads its own path");
	DONE();
}
