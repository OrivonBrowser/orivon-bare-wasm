// The tables of the computer: services, hosts, networks, mounted files, who is logged in, users and groups.
// build: fork
// covers: f:addmntent f:endmntent f:getgrgid f:getnetbyname f:getpwnam f:getpwuid f:getservbyport_r f:getutxent f:hasmntopt f:inet_ntoa f:pututxline
// covers: f:setmntent
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <mntent.h>
#include <utmp.h>
#include <utmpx.h>
#include <pwd.h>
#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

static void service(const char *name, const char *proto)
{
	struct servent *s = getservbyname(name, proto);
	if (s) printf("%s/%s is %d/%s\n", name, proto ? proto : "any", ntohs(s->s_port), s->s_proto);
	else printf("%s/%s unknown\n", name, proto ? proto : "any");
}

int main(void)
{
	service("http", "tcp");
	service("https", "tcp");
	service("ssh", "tcp");
	service("domain", "udp");
	service("smtp", 0);
	service("no-such-service", "tcp");
	struct servent *s = getservbyport(htons(443), "tcp");
	printf("443 is %s\n", s ? s->s_name : "-");
	struct servent entry, *found;
	char buf[512];
	int e = getservbyport_r(htons(22), "tcp", &entry, buf, sizeof buf, &found);
	printf("22 is %s %d\n", found ? found->s_name : "-", e);
	printf("small buffer %d\n", getservbyport_r(htons(22), "tcp", &entry, buf, 4, &found) == ERANGE);
	int count = 0, web = 0;
	setservent(1);
	while ((s = getservent())) count++, web |= !strcmp(s->s_name, "http");
	endservent();
	printf("services %d, http among them %d\n", count > 40, web);

	struct addrinfo *list, hints = { .ai_flags = AI_PASSIVE };
	int g = getaddrinfo(0, "http", &hints, &list);
	printf("getaddrinfo by service %d %d\n", g, g ? 0 : ntohs(((struct sockaddr_in *)list->ai_addr)->sin_port));

	struct hostent *h;
	int local = 0;
	sethostent(0);
	while ((h = gethostent())) local |= !strcmp(h->h_name, "localhost") && h->h_addrtype == AF_INET;
	endhostent();
	printf("localhost listed %d\n", local);
	h = gethostbyname("localhost");
	printf("localhost %s\n", h ? inet_ntoa(*(struct in_addr *)h->h_addr_list[0]) : "-");
	printf("unknown network %d\n", !getnetbyname("no-such-network"));

	FILE *f = setmntent("fstab", "w+");
	struct mntent in = { "/dev/a b", "/mnt/x y", "ext4", "rw,noatime,size=1", 1, 2 };
	printf("addmntent %d\n", addmntent(f, &in));
	in = (struct mntent){ "tmpfs", "/tmp", "tmpfs", "ro", 0, 0 };
	addmntent(f, &in);
	fputs("# a comment\n\n   \nshort /s none ro\n", f);
	rewind(f);
	struct mntent *m, out;
	while ((m = getmntent(f)))
		printf("<%s><%s><%s><%s> %d %d\n", m->mnt_fsname, m->mnt_dir, m->mnt_type, m->mnt_opts, m->mnt_freq, m->mnt_passno);
	rewind(f);
	m = getmntent_r(f, &out, buf, sizeof buf);
	printf("noatime %d, atime %d, size %d, rw %d\n", !!hasmntopt(m, "noatime"), !!hasmntopt(m, "atime"), !!hasmntopt(m, "size"),
		!!hasmntopt(m, "rw"));
	printf("closed %d\n", endmntent(f));
	printf("absent %d\n", !setmntent("none", "r"));

	close(open("utmp", O_CREAT | O_WRONLY | O_TRUNC, 0600));
	utmpxname("utmp");
	setutxent();
	printf("empty %d\n", !getutxent());
	struct utmpx u = { .ut_type = USER_PROCESS, .ut_pid = 100 };
	strcpy(u.ut_line, "pts/1"), strcpy(u.ut_id, "p1"), strcpy(u.ut_user, "ann");
	printf("put %d\n", !!pututxline(&u));
	u.ut_pid = 101, strcpy(u.ut_line, "pts/2"), strcpy(u.ut_id, "p2"), strcpy(u.ut_user, "bob");
	setutxent();
	printf("put %d\n", !!pututxline(&u));
	u.ut_type = DEAD_PROCESS, strcpy(u.ut_user, "");
	setutxent();
	printf("replaced %d\n", !!pututxline(&u));
	setutxent();
	struct utmpx *r;
	while ((r = getutxent())) printf("%d %.4s %.32s %.32s\n", r->ut_type, r->ut_id, r->ut_line, r->ut_user);
	setutxent();
	struct utmpx key = { 0 };
	strcpy(key.ut_line, "pts/1");
	r = getutxline(&key);
	printf("line %s\n", r ? r->ut_user : "-");
	setutxent();
	key.ut_type = USER_PROCESS, strcpy(key.ut_id, "p2");
	r = getutxid(&key);
	printf("id %s\n", r ? r->ut_line : "-");
	endutxent();
	updwtmpx("utmp", &u);
	utmpname("utmp");
	setutent();
	int n = 0;
	while (getutent()) n++;
	endutent();
	printf("records %d\n", n);
	utmpxname("none");
	setutxent();
	printf("no file: %d %d\n", !getutxent(), !pututxline(&u));

	struct passwd *me = getpwuid(getuid()), *root = getpwnam("root"), *no = getpwnam("nobody");
	printf("me %d, root %d %d %s, nobody %d\n", !!me, root ? (int)root->pw_uid : -1, root ? (int)root->pw_gid : -1,
		root ? root->pw_dir : "-", no ? (int)no->pw_uid : -1);
	printf("root by uid %s, ", getpwuid(0)->pw_name);
	printf("group %s, ", getgrgid(0)->gr_name);
	printf("%s\n", getgrnam("nogroup") ? "nogroup" : "-");
	int users = 0;
	setpwent();
	while ((me = getpwent())) users += !strcmp(me->pw_name, "root") || !strcmp(me->pw_name, "nobody");
	endpwent();
	printf("listed %d\n", users);
	me = getpwuid(getuid());
	gid_t groups[64];
	int ng = 64, own = 0;
	getgrouplist(me->pw_name, me->pw_gid, groups, &ng);
	for (int i = 0; i < ng; i++) own |= groups[i] == me->pw_gid;
	printf("own group listed %d\n", own);
	errno = 0;
	printf("unknown user %d %d\n", !getpwnam("no-such-user"), errno);
	char *login = getlogin();
	printf("login is the user or nothing %d\n", !login || !strcmp(login, me->pw_name));
	char *shell = getusershell();
	printf("a shell is listed %d\n", shell && shell[0] == '/');
	endusershell();
	return 0;
}
