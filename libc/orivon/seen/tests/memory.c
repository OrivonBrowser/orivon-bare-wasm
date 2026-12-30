// What a tab's programs may hold together: 6 GiB. Programs take a GiB each and stay, until one is refused with ENOMEM. No
// byte of it is written, so the computer gives none of it away.
// covers: l:30
// build: fork
// linux: no, a computer has no such limit for one tab
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#define MOST 10

int main(void) {
	int answers[2], stay[2], held = 0, refused = 0, started = 0;
	if (pipe(answers) || pipe(stay)) return 2;
	while (started < MOST && !refused) {
		pid_t child = fork();
		if (child < 0) { printf("fork refused with ENOMEM or EAGAIN: %d\n", errno == ENOMEM || errno == EAGAIN); refused = 1; break; }
		if (!child) {
			close(answers[0]);
			close(stay[1]);
			errno = 0;
			void *volatile block = malloc(1u << 30);
			char got = block ? 'y' : errno == ENOMEM ? 'n' : '?';
			write(answers[1], &got, 1);
			char end;
			read(stay[0], &end, 1);
			_exit(0);
		}
		started++;
		char got = 0;
		if (read(answers[0], &got, 1) != 1) return puts("a program ended without a word"), 1;
		if (got == 'y') held++;
		else { refused = 1; printf("refused with ENOMEM: %d\n", got == 'n'); }
	}
	close(stay[1]);
	while (wait(NULL) > 0) {}
	printf("refused at last: %d\n", refused);
	printf("between 3 and 6 GiB given: %d\n", held >= 3 && held <= 6);
	return 0;
}
