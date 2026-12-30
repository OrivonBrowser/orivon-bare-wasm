// covers: f:getpwnam f:getpwnam_r f:getpwuid f:getpwuid_r f:getpwent f:setpwent f:endpwent f:getgrnam f:getgrnam_r f:getgrgid f:getgrgid_r f:getgrent f:setgrent f:endgrent f:getgrouplist f:getspnam f:getspnam_r f:getspent f:setspent f:endspent f:lckpwdf f:ulckpwdf f:getusershell f:setusershell f:endusershell f:getlogin f:getlogin_r f:cuserid b:18 b:19 b:20
// The accounts of a program whose site ships its own /etc/passwd, /etc/group, /etc/shadow and /etc/shells: by name, by number, one
// after another, with buffers too short and from threads.
// linux: no, it reads files of /etc that the site ships
// limit: 120
// host: --dir site-accounts
#include <errno.h>
#include <grp.h>
#include <pthread.h>
#include <pwd.h>
#include <shadow.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void pw(const char *what, struct passwd *p) {
	if (!p) { printf("%s: none\n", what); return; }
	printf("%s: %s %s %u %u [%s] %s %s\n", what, p->pw_name, p->pw_passwd, p->pw_uid, p->pw_gid, p->pw_gecos, p->pw_dir, p->pw_shell);
}
static void gr(const char *what, struct group *g) {
	if (!g) { printf("%s: none\n", what); return; }
	printf("%s: %s %u", what, g->gr_name, g->gr_gid);
	for (char **m = g->gr_mem; *m; m++) printf(" %s", *m);
	puts("");
}
static void *many(void *arg) {
	long bad = 0;
	for (int i = 0; i < 50; i++) {
		struct passwd p, *r = 0;
		struct group g, *s = 0;
		char b[512];
		bad += getpwnam_r(i & 1 ? "ann" : "root", &p, b, sizeof b, &r) || !r || r->pw_uid != (i & 1 ? 1000 : 0);
		bad += getgrgid_r(i & 1 ? 10 : 100, &g, b, sizeof b, &s) || !s || strcmp(s->gr_name, i & 1 ? "wheel" : "users");
	}
	return (void *)bad;
}
int main(void) {
	setvbuf(stdout, 0, _IONBF, 0);

	pw("nam root", getpwnam("root"));
	pw("nam ann", getpwnam("ann"));
	errno = 0; pw("nam nobody-here", getpwnam("nobody-here")); printf("errno %d\n", errno);
	pw("nam empty", getpwnam(""));
	pw("nam prefix", getpwnam("an"));
	pw("uid 0", getpwuid(0));
	pw("uid 1001", getpwuid(1001));
	errno = 0; pw("uid 5", getpwuid(5)); printf("errno %d\n", errno);
	pw("own", getpwuid(getuid()));
	int need = -1;
	for (int size = 0; size <= 256; size++) {
		struct passwd p, *r = (void *)1;
		char b[256];
		int e = getpwnam_r("ann", &p, b, size, &r);
		if (!e && r == &p) { need = size; break; }
		if (e != ERANGE || r) { printf("short %d: %d %d\n", size, e, r != 0); break; }
	}
	printf("fits %d\n", need > 10 && need < 100);
	{
		struct passwd p, *r = (void *)1;
		char b[256];
		printf("nam_r missing %d", getpwnam_r("zz", &p, b, sizeof b, &r));
		printf(" %d\n", r == 0);
		int e = getpwuid_r(1000, &p, b, sizeof b, &r);
		printf("uid_r %d %s\n", e, r ? r->pw_dir : "-");
		printf("uid_r short %d\n", getpwuid_r(1000, &p, b, 3, &r) == ERANGE && !r);
	}
	setpwent();
	struct passwd *p;
	int n = 0;
	while (n < 10 && (p = getpwent())) { pw("ent", p); n++; }
	pw("past end", getpwent());
	setpwent();
	pw("rewound", getpwent());
	getpwnam("bo");
	pw("after a lookup", getpwent());
	endpwent();
	pw("after end", getpwent());
	endpwent();

	gr("grnam wheel", getgrnam("wheel"));
	gr("grnam none", getgrnam("zz"));
	gr("gid 100", getgrgid(100));
	gr("gid own", getgrgid(getgid()));
	gr("gid 7", getgrgid(7));
	{
		struct group g, *r = (void *)1;
		char b[256];
		int e = getgrnam_r("wheel", &g, b, sizeof b, &r);
		printf("grnam_r %d %s\n", e, r ? r->gr_mem[1] : "-");
		printf("grnam_r short %d\n", getgrnam_r("wheel", &g, b, 4, &r) == ERANGE && !r);
		e = getgrgid_r(29, &g, b, sizeof b, &r);
		printf("grgid_r %d %s\n", e, r ? r->gr_name : "-");
		printf("grgid_r missing %d", getgrgid_r(77, &g, b, sizeof b, &r));
		printf(" %d\n", !r);
	}
	setgrent();
	struct group *g;
	for (n = 0; n < 10 && (g = getgrent()); n++) gr("grent", g);
	setgrent();
	gr("grent rewound", getgrent());
	getgrent();
	endgrent();
	gr("grent after end", getgrent());
	endgrent();

	const char *who[] = {"ann", "bo", "root", "zz"};
	for (int i = 0; i < 4; i++) {
		gid_t l[10];
		int c = 10, r = getgrouplist(who[i], 100, l, &c);
		printf("grouplist %s: %d %d:", who[i], r, c);
		for (int k = 0; k < c && k < 10; k++) printf(" %u", l[k]);
		puts("");
	}
	{
		gid_t l[2] = {55, 55};
		int c = 1, r = getgrouplist("ann", 100, l, &c);
		printf("grouplist short %d %d first %u untouched %d\n", r, c, l[0], l[1] == 55);
		c = 0;
		r = getgrouplist("ann", 100, l, &c);
		printf("grouplist zero %d %d\n", r, c);
	}

	struct spwd *s = getspnam("ann");
	printf("spnam %s %s %ld %ld\n", s ? s->sp_namp : "none", s ? s->sp_pwdp : "-", s ? s->sp_lstchg : 0, s ? s->sp_expire : 0);
	printf("spnam none %d\n", !getspnam("bo"));
	{
		struct spwd sp, *r = (void *)1;
		char b[256];
		int e = getspnam_r("root", &sp, b, sizeof b, &r);
		printf("spnam_r %d %s\n", e, r ? r->sp_pwdp : "-");
		e = getspnam_r("root", &sp, b, 4, &r);
		printf("spnam_r short %d %d\n", e == ERANGE, !r);
		e = getspnam_r("zz", &sp, b, sizeof b, &r);
		printf("spnam_r missing %d %d\n", e == 0 || e == ENOENT, !r);
	}
	setspent();
	for (n = 0; n < 10 && (s = getspent()); n++) printf("spent %s\n", s->sp_namp);
	setspent();
	s = getspent();
	printf("spent rewound %s\n", s ? s->sp_namp : "none");
	endspent();
	s = getspent();
	printf("spent after end %s\n", s ? s->sp_namp : "none");
	endspent();

	printf("lckpwdf %d\n", lckpwdf());
	printf("lckpwdf twice %d\n", lckpwdf());
	printf("ulckpwdf %d\n", ulckpwdf());
	printf("ulckpwdf again %d\n", ulckpwdf());
	printf("lock anew %d", lckpwdf());
	printf(" %d\n", ulckpwdf());

	setusershell();
	char *sh;
	for (n = 0; n < 10 && (sh = getusershell()); n++) printf("shell %s\n", sh);
	setusershell();
	sh = getusershell();
	printf("shell rewound %s\n", sh ? sh : "none");
	endusershell();
	sh = getusershell();
	printf("shell after end %s\n", sh ? sh : "none");
	endusershell();

	char *l = getlogin();
	printf("login %s\n", l ? l : "none");
	char b[64] = "";
	int e = getlogin_r(b, sizeof b);
	printf("login_r %d %s\n", e, b);
	printf("login_r short %d\n", getlogin_r(b, 1) == ERANGE);
	char cu[64] = "";
	char *c = cuserid(cu);
	printf("cuserid %s %d\n", cu, c == cu);
	c = cuserid(0);
	printf("cuserid null %s\n", c ? c : "none");

	pthread_t t[16];
	long bad = 0;
	for (int i = 0; i < 16; i++) pthread_create(&t[i], 0, many, 0);
	for (int i = 0; i < 16; i++) { void *v; pthread_join(t[i], &v); bad += (long)v; }
	printf("16 threads bad %ld\n", bad);
	return 0;
}
