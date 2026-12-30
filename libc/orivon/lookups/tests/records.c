// covers: f:fgetpwent f:putpwent f:fgetgrent f:putgrent f:fgetspent f:putspent
// The account files read and written by the calls that take a stream, over good and broken lines.
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <shadow.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *s(const char *x) { return x ? x : "(null)"; }
static FILE *with(const char *text) {
	FILE *f = tmpfile();
	fputs(text, f);
	rewind(f);
	return f;
}
static void cat(FILE *f) {
	int c;
	rewind(f);
	while ((c = getc(f)) != EOF) putchar(c);
	puts("--");
}
int main(void) {
	FILE *f = with("root:x:0:0:root:/root:/bin/bash\n\nbroken line\nann::1000:100::/home/ann:\nb:x:12:13:Bo, Room 1,,:/h/b:/bin/sh\nshort:x:1:2:g:/h\nnum:x:abc:2:g:/h:/s\nneg:x:-1:2:g:/h:/s\nbig:x:4294967294:4294967295:g:/h:/s\nlast:*:7:8:L:/l:/bin/false");
	struct passwd *p;
	int n = 0;
	while (n++ < 20 && (p = fgetpwent(f)))
		printf("pw %s|%s|%u|%u|%s|%s|%s\n", s(p->pw_name), s(p->pw_passwd), p->pw_uid, p->pw_gid, s(p->pw_gecos), s(p->pw_dir), s(p->pw_shell));
	printf("pw end again %d\n", !fgetpwent(f));
	fclose(f);
	f = with("\n");
	printf("pw empty %d\n", !fgetpwent(f));
	fclose(f);
	{
		char line[6000];
		strcpy(line, "long:x:5:5:");
		memset(line + 11, 'g', 5000);
		strcpy(line + 5011, ":/h:/s\nnext:x:6:6:::\n");
		f = with(line);
		p = fgetpwent(f);
		printf("pw long %s %zu %s\n", p ? p->pw_name : "-", p ? strlen(p->pw_gecos) : 0, p ? p->pw_shell : "-");
		p = fgetpwent(f);
		printf("pw next %s\n", p ? p->pw_name : "-");
		fclose(f);
	}
	f = tmpfile();
	struct passwd w = {"new", "x", 42, 43, "New,,,", "/home/new", "/bin/sh"}, z = {"nil", 0, 0, 0, 0, 0, 0};
	printf("putpwent %d\n", putpwent(&w, f));
	printf("putpwent nulls %d\n", putpwent(&z, f));
	cat(f);
	fclose(f);

	f = with("root:x:0:\nwheel:x:10:ann,bo\nbad\nempty:x:11:\nsp:x:12:a, b\ntrail:x:13:a,,b,\nnum:x:zz:a\n");
	struct group *g;
	n = 0;
	while (n++ < 20 && (g = fgetgrent(f))) {
		printf("gr %s|%s|%u|", g->gr_name, s(g->gr_passwd), g->gr_gid);
		for (char **m = g->gr_mem; *m; m++) printf("[%s]", *m);
		puts("");
	}
	fclose(f);
	{
		FILE *out = tmpfile();
		char *mem[] = {"x", "y", 0}, *none[] = {0};
		struct group a = {"g1", "x", 5, mem}, b = {"g2", "*", 6, none};
		int r1 = putgrent(&a, out), r2 = putgrent(&b, out);
		printf("putgrent %d %d\n", r1, r2);
		cat(out);
		fclose(out);
	}
	{
		static char line[40000];
		char *e = line + sprintf(line, "many:x:9:");
		for (int i = 0; i < 2000; i++) e += sprintf(e, "%su%d", i ? "," : "", i);
		strcpy(e, "\n");
		f = with(line);
		g = fgetgrent(f);
		for (n = 0; g && g->gr_mem[n]; n++);
		printf("gr many %d %s\n", n, n == 2000 ? g->gr_mem[1999] : "-");
		fclose(f);
	}

	f = with("root:!:19000:0:99999:7:::\nann:$6$x$y:19001:1:2:3:4:5:6\nbare:x::::::::\nbad:x:1\nend:x:1:2:3:4:5:6:7");
	struct spwd *sp;
	n = 0;
	while (n++ < 10 && (sp = fgetspent(f)))
		printf("sp %s|%s|%ld|%ld|%ld|%ld|%ld|%ld|%ld\n", sp->sp_namp, s(sp->sp_pwdp), sp->sp_lstchg, sp->sp_min, sp->sp_max, sp->sp_warn, sp->sp_inact, sp->sp_expire, (long)sp->sp_flag);
	fclose(f);
	{
		FILE *out = tmpfile();
		struct spwd a = {"s1", "h", 1, 2, 3, 4, 5, 6, 7}, b = {"s2", "!", -1, -1, -1, -1, -1, -1, (unsigned long)-1};
		int r1 = putspent(&a, out), r2 = putspent(&b, out);
		printf("putspent %d %d\n", r1, r2);
		cat(out);
		fclose(out);
	}
	return 0;
}
