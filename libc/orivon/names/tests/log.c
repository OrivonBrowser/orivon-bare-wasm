// syslog with no program listening: the call goes through and the line is kept, by LOG_PERROR on standard error too.
#include <syslog.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

int main(void)
{
	dup2(1, 2);
	setvbuf(stdout, 0, _IONBF, 0);
	openlog("tag", LOG_PERROR | LOG_NDELAY, LOG_USER);
	errno = ENOENT;
	syslog(LOG_ERR, "cannot open %d: %m", 1);
	setlogmask(LOG_UPTO(LOG_WARNING));
	syslog(LOG_INFO, "masked");
	closelog();
	openlog("tag", 0, LOG_DAEMON);
	syslog(LOG_WARNING, "quiet");
	closelog();
	puts("done");
	return 0;
}
