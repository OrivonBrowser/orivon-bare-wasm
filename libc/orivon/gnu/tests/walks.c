// The walks through accounts, services, protocols, networks and hosts that answer in the caller's memory: each entry is the one the
// plain walk gives, a buffer too small is ERANGE and leaves the walk where it was, and the end is ENOENT.
#define _GNU_SOURCE
#include <errno.h>
#include <grp.h>
#include <netdb.h>
#include <pwd.h>
#include <shadow.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *name(int e) { return e ? strerrorname_np(e) : "0"; }

int main(void)
{
	char small[24], big[4096];
	int e;
	FILE *f = tmpfile();
	fputs("root:x:0:0:root:/root:/bin/sh\nada:x:1000:1000:Ada Lovelace,,,:/home/ada:/bin/bash\nlast::7:8::/:\n", f);
	rewind(f);
	struct passwd pw, *p;
	while (!(e = fgetpwent_r(f, &pw, big, sizeof big, &p))) printf("pw %s %s %d %d %s %s %s %d\n", p->pw_name, p->pw_passwd, (int)p->pw_uid, (int)p->pw_gid, p->pw_gecos, p->pw_dir, p->pw_shell, p == &pw);
	printf("end %s %d\n", name(e), !p);
	rewind(f);
	e = fgetpwent_r(f, &pw, small, 8, &p);
	printf("small %s %d", name(e), !p);
	e = fgetpwent_r(f, &pw, big, sizeof big, &p);
	printf(" again %s %s\n", name(e), p->pw_name);
	fclose(f);

	f = tmpfile();
	fputs("root:x:0:\nstaff:x:50:ada,grace,linus\nempty::51:\n", f);
	rewind(f);
	struct group gr, *g;
	while (!(e = fgetgrent_r(f, &gr, big, sizeof big, &g))) {
		printf("gr %s %s %d", g->gr_name, g->gr_passwd, (int)g->gr_gid);
		for (char **m = g->gr_mem; *m; m++) printf(" %s", *m);
		printf("\n");
	}
	printf("end %s %d\n", name(e), !g);
	rewind(f);
	fgetgrent_r(f, &gr, big, sizeof big, &g);
	e = fgetgrent_r(f, &gr, small, sizeof small, &g);
	printf("small %s %d", name(e), !g);
	e = fgetgrent_r(f, &gr, big, sizeof big, &g);
	printf(" again %s %s\n", name(e), g->gr_name);
	fclose(f);

	f = tmpfile();
	fputs("root:*:19000:0:99999:7:::\nada:$6$x$y:1:2:3:4:5:6:7\n", f);
	rewind(f);
	struct spwd sp, *s;
	while (!(e = fgetspent_r(f, &sp, big, sizeof big, &s))) printf("sp %s %s %ld %ld %ld %ld %ld %ld\n", s->sp_namp, s->sp_pwdp, s->sp_lstchg, s->sp_min, s->sp_max, s->sp_warn, s->sp_inact, s->sp_expire);
	printf("end %s %d\n", name(e), !s);
	rewind(f);
	e = fgetspent_r(f, &sp, small, 8, &s);
	printf("small %s", name(e));
	e = fgetspent_r(f, &sp, big, sizeof big, &s);
	printf(" again %s %s\n", name(e), s->sp_namp);
	fclose(f);
	e = sgetspent_r("eve:pw:10::::::", &sp, big, sizeof big, &s);
	printf("sget %s %s %ld %ld", name(e), s->sp_namp, s->sp_lstchg, s->sp_min);
	e = sgetspent_r("eve:pw:10::::::", &sp, small, 4, &s);
	printf(" small %s\n", name(e));

	// The computer's own tables: the same entries as the plain walk.
	int same = 0, all = 0;
	setpwent();
	while (!getpwent_r(&pw, big, sizeof big, &p)) all++;
	setpwent();
	for (struct passwd *q; (q = getpwent()); same++);
	endpwent();
	printf("getpwent_r all %d some %d\n", all == same, all > 0);
	all = same = 0;
	setgrent();
	while (!getgrent_r(&gr, big, sizeof big, &g)) all++;
	setgrent();
	while (getgrent()) same++;
	endgrent();
	printf("getgrent_r all %d some %d\n", all == same, all > 0);

	struct servent se, *v;
	setservent(1);
	all = same = 0;
	char first[64] = "", kept[64];
	while (!(e = getservent_r(&se, big, sizeof big, &v))) {
		if (!all++) snprintf(first, sizeof first, "%s/%s", v->s_name, v->s_proto);
	}
	printf("getservent_r some %d end %s %d\n", all > 0, name(e), !v);
	setservent(1);
	e = getservent_r(&se, small, 4, &v);
	printf("small %s", name(e));
	e = getservent_r(&se, big, sizeof big, &v);
	snprintf(kept, sizeof kept, "%s/%s", v->s_name, v->s_proto);
	printf(" again the first %d\n", !strcmp(first, kept));
	setservent(1);
	while (getservent()) same++;
	endservent();
	printf("as many as getservent %d\n", all == same);

	struct protoent pe, *o;
	setprotoent(1);
	int tcp = 0, udp = 0;
	e = getprotoent_r(&pe, small, 4, &o);
	printf("protocols: small %s", name(e));
	while (!(e = getprotoent_r(&pe, big, sizeof big, &o))) {
		if (o->p_proto == 6) tcp += !strcmp(o->p_name, "tcp") && !strcmp(o->p_aliases[0], "TCP") && !o->p_aliases[1];
		if (o->p_proto == 17) udp += !strcmp(o->p_name, "udp");
		if (!strcmp(o->p_name, "ip")) printf(" first is ip,");
	}
	printf(" tcp %d udp %d end %s\n", tcp, udp, name(e));
	endprotoent();

	struct netent ne, *n;
	int h = 77;
	setnetent(1);
	while (!(e = getnetent_r(&ne, big, sizeof big, &n, &h)));
	printf("networks end %s %d\n", name(e), !n);
	endnetent();
	e = getnetbyname_r("no-such-network", &ne, big, sizeof big, &n, &h);
	printf("no network %d %d\n", e, !n);
	struct hostent he, *a;
	sethostent(1);
	int loop = 0;
	while (!(e = gethostent_r(&he, big, sizeof big, &a, &h)))
		if (!strcmp(a->h_name, "localhost")) loop |= a->h_addrtype == AF_INET && a->h_length == 4 && !memcmp(a->h_addr_list[0], "\177\0\0\1", 4) && !a->h_addr_list[1];
	printf("hosts: localhost %d end %s h_errno %d\n", loop, name(e), h);
	endhostent();
	char *x, *y, *z;
	setnetgrent("nobody-has-this");
	printf("netgroup %d", getnetgrent(&x, &y, &z));
	printf(" %d\n", getnetgrent_r(&x, &y, &z, big, sizeof big));
	endnetgrent();
	return 0;
}
