// mremap of part of a mapping, whose next pages are taken: by the mapping itself, or by another.
// build: fork
// covers: f:fork f:mremap f:shmdt
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *said (void *r)
{
	return r != MAP_FAILED ? "moved or grown" : errno == ENOMEM ? "ENOMEM" : errno == EINVAL ? "EINVAL" : errno == EFAULT ? "EFAULT" : "other";
}
static void one (const char *name, char *m, long page)
{
	printf("%s, first page to two in place: %s\n", name, said(mremap(m, page, 2 * page, 0)));
	strcpy(m, "first");
	strcpy(m + page, "second");
	printf("  still holds %s and %s\n", m, m + page);
}
int main (void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	long page = sysconf(_SC_PAGESIZE);
	one("private anonymous", mmap(0, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0), page);
	one("shared anonymous", mmap(0, 2 * page, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0), page);
	int id = shmget(IPC_PRIVATE, 2 * page, IPC_CREAT | 0600);
	char *s = shmat(id, 0, 0);
	one("System V segment", s, page);
	printf("detach %d\n", shmdt(s));
	shmctl(id, IPC_RMID, 0);
	id = shmget(IPC_PRIVATE, 2 * page, IPC_CREAT | 0600);
	s = shmat(id, 0, 0);
	if (fork() == 0) {
		printf("in a child: %s\n", said(mremap(s, page, 2 * page, 0)));
		return 0;
	}
	wait(0);
	shmdt(s);
	shmctl(id, IPC_RMID, 0);
	return 0;
}
