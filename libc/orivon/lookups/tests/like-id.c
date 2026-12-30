// covers: f:getpwnam f:getpwuid f:getgrgid f:getgrouplist f:getlogin f:getuid f:geteuid f:getgid f:getegid f:getgroups f:getutxent f:setutxent f:endutxent f:utmpxname f:pututxline f:getpwnam_r
// What id, groups, whoami, logname and who do (coreutils): the user by number and name, the groups with the buffer grown until
// it serves, and a file of login records read as who reads it.
#define _GNU_SOURCE
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <utmpx.h>

static int mgetgroups(const char *user, gid_t gid, gid_t **out) {
	int max = 1;
	gid_t *g = malloc(max * sizeof *g);
	for (;;) {
		int last = max, ng = getgrouplist(user, gid, g, &max);
		if (ng < 0 && last == max) max *= 2;
		g = realloc(g, (max ? max : 1) * sizeof *g);
		if (ng >= 0) { *out = g; return max; }
		if (max > 100000) return -1;
	}
}
int main(void) {
	uid_t ruid = getuid(), euid = geteuid();
	gid_t rgid = getgid(), egid = getegid();
	printf("same %d %d\n", ruid == euid, rgid == egid);
	struct passwd *p = getpwuid(ruid);
	if (p) {
		char name[256];
		snprintf(name, sizeof name, "%s", p->pw_name);
		gid_t pg = p->pw_gid;
		struct passwd *q = getpwnam(name);
		printf("named %d round %d group %d\n", *name != 0, q && q->pw_uid == ruid, pg == rgid);
		struct group *gr = getgrgid(rgid);
		printf("group named %d\n", gr && *gr->gr_name);
		gid_t *g;
		int n = mgetgroups(name, pg, &g), found = 0;
		for (int i = 0; i < n; i++) found |= g[i] == pg;
		printf("groups %d has primary %d\n", n >= 1, found);
		free(g);
		struct passwd ps, *pr;
		char buf[4096];
		int e = getpwnam_r(name, &ps, buf, sizeof buf, &pr);
		printf("r %d %d\n", e, pr == &ps);
	} else
		printf("uid has no name\n");
	int n = getgroups(0, 0);
	gid_t many[256];
	printf("getgroups %d\n", n >= 0 && getgroups(256, many) == n);
	errno = 0;
	struct passwd *no = getpwnam("no-such-user-here");
	printf("unknown %d errno %d\n", !no, errno == 0 || errno == ENOENT);
	char *login = getlogin();
	// Linux has none without a login terminal; a program here has the user's name, which the table says.
	printf("logname %s\n", !login || (p && !strcmp(login, getpwuid(ruid)->pw_name)) ? "me or none" : "another");

	/* who: every record of the file, the users among them */
	FILE *f = fopen("who.utmp", "w");
	if (!f) { perror("who.utmp"); return 1; }
	fclose(f);
	utmpxname("who.utmp");
	for (int i = 0; i < 5; i++) {
		struct utmpx u = {0};
		u.ut_type = i == 0 ? BOOT_TIME : i == 3 ? DEAD_PROCESS : USER_PROCESS;
		u.ut_pid = 100 + i;
		u.ut_tv.tv_sec = 1000000 + i;
		snprintf(u.ut_id, sizeof u.ut_id, "%d", i);
		snprintf(u.ut_line, sizeof u.ut_line, "pts/%d", i);
		snprintf(u.ut_user, sizeof u.ut_user, "user%d", i);
		snprintf(u.ut_host, sizeof u.ut_host, "host%d.example", i);
		setutxent();
		printf("put %d\n", pututxline(&u) != 0);
	}
	endutxent();
	utmpxname("who.utmp");
	setutxent();
	struct utmpx *u;
	int users = 0, all = 0;
	while ((u = getutxent())) {
		all++;
		if (u->ut_type == USER_PROCESS && u->ut_user[0]) {
			users++;
			printf("%.*s %.*s %ld (%.*s)\n", (int)sizeof u->ut_user, u->ut_user, (int)sizeof u->ut_line, u->ut_line,
				(long)u->ut_tv.tv_sec, (int)sizeof u->ut_host, u->ut_host);
		}
	}
	endutxent();
	printf("# users=%d of %d\n", users, all);
	unlink("who.utmp");
	return 0;
}
