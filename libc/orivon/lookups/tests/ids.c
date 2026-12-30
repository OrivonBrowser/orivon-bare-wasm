// covers: f:getuid f:geteuid f:getgid f:getegid f:setuid f:seteuid f:setgid f:setegid f:setreuid f:setregid f:setresuid f:setresgid f:getresuid f:getresgid f:setfsuid f:setfsgid f:setgroups f:initgroups f:getgroups f:issetugid
// What an ordinary user sees: its own ids whatever it asks, and EPERM for what needs a privilege. Numbers are printed as "mine"
// or not, since Linux's user is not 0. issetugid is a BSD call that glibc lacks.
// build: fork
// limit: 120
// linux: no, the users differ: the table says they are always 0
#include <errno.h>
#include <grp.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/fsuid.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __GLIBC__
// Linux's library has no such call: no program there is set-uid here, so 0.
int issetugid(void) { return 0; }
#else
extern int issetugid(void);
#endif
static void say(const char *what, int r) {
	printf("%s %d %s\n", what, r, r ? (errno == EPERM ? "EPERM" : errno == EINVAL ? "EINVAL" : errno == EFAULT ? "EFAULT" : strerror(errno)) : "");
}
static void ids(const char *when) {
	uid_t r = 7, e = 7, s = 7;
	gid_t R = 7, E = 7, S = 7;
	int a = getresuid(&r, &e, &s), b = getresgid(&R, &E, &S);
	printf("%s: %d %d %d %d res %d %u %u %u %d %u %u %u\n", when, (int)getuid(), (int)geteuid(), (int)getgid(), (int)getegid(), a, r, e, s, b, R, E, S);
}
static void *thread(void *v) { ids("thread"); return 0; }
int main(void) {
	setvbuf(stdout, 0, _IONBF, 0);
	ids("start");
	say("setuid 0", setuid(getuid()));
	say("seteuid own", seteuid(geteuid()));
	say("setgid own", setgid(getgid()));
	say("setegid own", setegid(getegid()));
	say("setreuid own", setreuid(getuid(), geteuid()));
	say("setreuid -1", setreuid(-1, -1));
	say("setregid own", setregid(getgid(), getegid()));
	say("setregid -1", setregid(-1, -1));
	say("setresuid own", setresuid(getuid(), getuid(), getuid()));
	say("setresuid -1", setresuid(-1, -1, -1));
	say("setresgid own", setresgid(getgid(), getgid(), getgid()));
	say("setresgid -1", setresgid(-1, -1, -1));
	errno = 0; say("setreuid other", setreuid(4242, 4242));
	errno = 0; say("setregid other", setregid(4242, 4242));
	errno = 0; say("setresuid other", setresuid(4242, -1, -1));
	errno = 0; say("setresuid other e", setresuid(-1, 4242, -1));
	errno = 0; say("setresuid other s", setresuid(-1, -1, 4242));
	errno = 0; say("setresgid other", setresgid(4242, -1, -1));
	printf("fsuid %d %d %d\n", setfsuid(-1), setfsuid(4242), setfsuid(-1));
	printf("fsgid %d %d %d\n", setfsgid(-1), setfsgid(4242), setfsgid(-1));
	errno = 0; say("setgroups 0", setgroups(0, 0));
	gid_t g[4] = {1, 2, 3, 4};
	errno = 0; say("setgroups 4", setgroups(4, g));
	errno = 0; say("initgroups", initgroups("root", 0));
	int n = getgroups(0, 0);
	printf("getgroups count %d\n", n >= 0);
	gid_t have[64];
	memset(have, 0x55, sizeof have);
	int m = getgroups(64, have);
	printf("getgroups same %d\n", m == n);
	errno = 0; printf("getgroups negative %d %d\n", getgroups(-1, have), errno == EINVAL);
	printf("issetugid %d\n", issetugid());
	/* what the table says of the ids: setting another answers, and nothing changes */
	errno = 0; say("setuid other", setuid(4242));
	errno = 0; say("seteuid other", seteuid(4242));
	errno = 0; say("setgid other", setgid(4242));
	errno = 0; say("setegid other", setegid(4242));
	ids("after");
	pthread_t t;
	pthread_create(&t, 0, thread, 0);
	pthread_join(t, 0);
	fflush(stdout);
	if (!fork()) { ids("child"); fflush(stdout); _exit(0); }
	wait(0);
	return 0;
}
