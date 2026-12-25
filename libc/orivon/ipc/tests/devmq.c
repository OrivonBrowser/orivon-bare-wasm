// linux: no, /dev/mqueue needs a mount of its own; devmq.expected is what Linux prints with one
#include "common.h"
#include <dirent.h>
#include <mqueue.h>
#include <sys/stat.h>

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	mq_unlink("/orivon-dev");
	mqd_t q = mq_open("/orivon-dev", O_RDWR | O_CREAT, 0600, (void *)0);
	mq_send(q, "four", 4, 0);
	DIR *d = opendir("/dev/mqueue");
	int seen = 0;
	for (struct dirent *e; d && (e = readdir(d));) seen += !strcmp(e->d_name, "orivon-dev");
	printf("listed %d\n", seen);
	struct stat st;
	say("stat", stat("/dev/mqueue/orivon-dev", &st));
	printf("regular %d size %ld\n", S_ISREG(st.st_mode), (long)st.st_size);
	char line[128] = "";
	FILE *f = fopen("/dev/mqueue/orivon-dev", "r");
	if (f && fgets(line, sizeof line, f)) printf("%s", line);
	say("remove", unlink("/dev/mqueue/orivon-dev"));
	say("gone", mq_open("/orivon-dev", O_RDONLY));
	say("remove again", unlink("/dev/mqueue/orivon-dev"));
	return 0;
}
