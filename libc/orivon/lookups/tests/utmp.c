// covers: f:utmpname f:setutent f:getutent f:endutent f:getutid f:getutline f:pututline f:updwtmp f:utmpxname f:setutxent f:getutxent f:endutxent f:getutxid f:getutxline f:pututxline f:updwtmpx
// Login records in a file the program names: written, replaced by id, found by id and by line, walked, appended.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utmp.h>
#include <utmpx.h>

static struct utmpx rec(short type, const char *id, const char *line, const char *user, int pid) {
	struct utmpx u;
	memset(&u, 0, sizeof u);
	u.ut_type = type; u.ut_pid = pid;
	strncpy(u.ut_id, id, sizeof u.ut_id);
	strncpy(u.ut_line, line, sizeof u.ut_line - 1);
	strncpy(u.ut_user, user, sizeof u.ut_user - 1);
	u.ut_tv.tv_sec = 1000 + pid;
	return u;
}
static void show(const char *what, const struct utmpx *u) {
	if (!u) { printf("%s: none\n", what); return; }
	printf("%s: %d %d %.4s %s %s %ld\n", what, u->ut_type, u->ut_pid, u->ut_id, u->ut_line, u->ut_user, (long)u->ut_tv.tv_sec);
}
static void walk(const char *what) {
	setutxent();
	struct utmpx *u;
	int n = 0;
	while (n < 20 && (u = getutxent())) { show(what, u); n++; }
	printf("%s: %d records\n", what, n);
}
static long size(const char *p) {
	struct stat s;
	return stat(p, &s) ? -1 : (long)s.st_size;
}
int main(void) {
	unlink("ut"); unlink("wt"); unlink("ot");
	FILE *f = fopen("ut", "w"); fclose(f);
	int r = utmpxname("ut");
	printf("utmpxname %d\n", r);
	walk("empty");
	struct utmpx a = rec(USER_PROCESS, "s/1", "pts/1", "ann", 11), b = rec(USER_PROCESS, "s/2", "pts/2", "bo", 12),
		c = rec(LOGIN_PROCESS, "s/3", "tty3", "LOGIN", 13), t = rec(BOOT_TIME, "", "~", "reboot", 0);
	setutxent();
	show("put a", pututxline(&a));
	show("put b", pututxline(&b));
	setutxent();
	show("put c", pututxline(&c));
	show("put boot", pututxline(&t));
	walk("four");
	printf("size %ld\n", size("ut") / (long)sizeof a);
	struct utmpx k = rec(DEAD_PROCESS, "s/1", "", "", 0), *g;
	setutxent();
	show("id dead for s/1", getutxid(&k));
	k = rec(BOOT_TIME, "", "", "", 0);
	setutxent();
	show("id boot", getutxid(&k));
	k = rec(RUN_LVL, "", "", "", 0);
	setutxent();
	show("id runlevel", getutxid(&k));
	k = rec(USER_PROCESS, "zz", "", "", 0);
	setutxent();
	show("id unknown", getutxid(&k));
	k = rec(0, "", "pts/2", "", 0);
	setutxent();
	show("line pts/2", getutxline(&k));
	k = rec(0, "", "tty3", "", 0);
	setutxent();
	show("line tty3", getutxline(&k));
	k = rec(0, "", "nowhere", "", 0);
	setutxent();
	show("line none", getutxline(&k));
	struct utmpx a2 = rec(DEAD_PROCESS, "s/1", "pts/1", "", 11);
	setutxent();
	show("replace a", pututxline(&a2));
	walk("replaced");
	/* without rewinding first */
	struct utmpx d = rec(USER_PROCESS, "s/4", "pts/4", "di", 14);
	setutxent();
	getutxent();
	show("put d from the middle", pututxline(&d));
	walk("five");
	endutxent();
	show("first after end", getutxent());
	setutxent();
	endutxent();

	updwtmpx("wt", &a);
	printf("wt absent %ld\n", size("wt"));
	f = fopen("wt", "w"); fclose(f);
	updwtmpx("wt", &a);
	updwtmpx("wt", &b);
	printf("wt records %ld\n", size("wt") / (long)sizeof a);
	utmpxname("wt");
	walk("wtmp");
	endutxent();
	utmpxname("no-such-file");
	walk("missing");
	printf("missing not made %ld\n", size("no-such-file"));
	setutxent();
	errno = 0;
	printf("put missing %d\n", !pututxline(&a));
	endutxent();

	f = fopen("ot", "w"); fclose(f);
	r = utmpname("ot");
	printf("utmpname %d\n", r);
	struct utmp o, *p;
	memset(&o, 0, sizeof o);
	o.ut_type = USER_PROCESS; o.ut_pid = 77;
	memcpy(o.ut_id, "s/9", 3);
	strcpy(o.ut_line, "pts/9");
	strcpy(o.ut_user, "cy");
	o.ut_tv.tv_sec = 5;
	setutent();
	p = pututline(&o);
	printf("pututline %d\n", p != 0);
	setutent();
	p = getutent();
	printf("getutent %s %s %d\n", p ? p->ut_user : "-", p ? p->ut_line : "-", p ? p->ut_pid : 0);
	printf("getutent end %d\n", !getutent());
	struct utmp q = o;
	setutent();
	p = getutid(&q);
	printf("getutid %s\n", p ? p->ut_line : "-");
	setutent();
	p = getutline(&q);
	printf("getutline %s\n", p ? p->ut_user : "-");
	getutent();
	endutent();
	p = getutent();
	printf("after end from the start %d\n", p && p->ut_pid == 77);
	endutent();
	f = fopen("ow", "w"); fclose(f);
	updwtmp("ow", &o);
	updwtmp("ow", &o);
	printf("updwtmp records %ld\n", size("ow") / (long)sizeof o);
	printf("same size %d\n", sizeof(struct utmp) == sizeof(struct utmpx));
	return 0;
}
