// build: fork
#include "common.h"
#include <semaphore.h>

static void done(const char *what, int r) { printf("%s %d %s\n", what, r, r < 0 ? err() : "ok"); }

int main(int argc, char **argv)
{
	setvbuf(stdout, 0, _IONBF, 0);
	if (argc > 1) {
		sem_t *s = sem_open("/orivon-named", 0);
		done("exec open", s == SEM_FAILED ? -1 : 0);
		done("exec post", sem_post(s));
		return 0;
	}
	sem_unlink("/orivon-named");
	sem_t *s = sem_open("/orivon-named", O_CREAT | O_EXCL, 0600, 0);
	done("create", s == SEM_FAILED ? -1 : 0);
	sem_t *again = sem_open("/orivon-named", O_CREAT | O_EXCL, 0600, 0);
	done("create again", again == SEM_FAILED ? -1 : 0);
	sem_t *same = sem_open("/orivon-named", 0);
	printf("same address %d\n", same == s);
	sem_t *none = sem_open("/orivon-none", 0);
	done("absent", none == SEM_FAILED ? -1 : 0);
	pid_t p = fork();
	if (p == 0) {
		usleep(100000);
		sem_post(s);
		_exit(0);
	}
	done("wait for child", sem_wait(s));
	waitpid(p, 0, 0);
	p = fork();
	if (p == 0) {
		execl("/proc/self/exe", argv[0], "child", (char *)0);
		execl(argv[0], argv[0], "child", (char *)0);
		_exit(9);
	}
	struct timespec at;
	clock_gettime(CLOCK_REALTIME, &at);
	at.tv_sec += 5;
	int woke = sem_timedwait(s, &at);
	int status;
	waitpid(p, &status, 0);
	done("wait for exec", woke);
	printf("child status %d\n", status);
	done("trywait empty", sem_trywait(s));
	clock_gettime(CLOCK_REALTIME, &at);
	at.tv_nsec += 50000000;
	if (at.tv_nsec >= 1000000000) at.tv_sec++, at.tv_nsec -= 1000000000;
	done("timed out", sem_timedwait(s, &at));
	sem_post(s);
	sem_post(s);
	int v = -1;
	sem_getvalue(s, &v);
	printf("value %d\n", v);
	done("unlink", sem_unlink("/orivon-named"));
	done("unlink again", sem_unlink("/orivon-named"));
	done("unlink empty", sem_unlink(""));
	done("post after unlink", sem_post(s));
	done("close", sem_close(same));
	done("close 2", sem_close(s));
	return 0;
}
