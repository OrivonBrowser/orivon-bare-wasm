// covers: f:access f:getpwnam f:open f:stat f:strspn f:write
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <netdb.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SAY(x) printf("%s: %s\n", #x, (x) ? "yes" : "no")

static char buf[1 << 20];

static int slurp(const char *path)
{
	FILE *f = fopen(path, "r");
	if (!f) return -1;
	int n = fread(buf, 1, sizeof buf - 1, f);
	fclose(f);
	buf[n] = 0;
	return n;
}

int main(void)
{
	struct stat st;
	SAY(stat("/etc", &st) == 0 && S_ISDIR(st.st_mode));
	SAY(stat("/etc/passwd", &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size == slurp("/etc/passwd"));
	struct passwd *pw = getpwuid(getuid());
	SAY(pw && pw->pw_dir[0] == '/');
	SAY(getpwnam("root") && getpwnam("root")->pw_uid == 0);
	struct group *gr = getgrgid(getgid());
	SAY(gr != 0);
	errno = 0;
	SAY(open("/etc/shadow", O_RDONLY) == -1 && errno == EACCES);
	errno = 0;
	SAY(open("/etc/passwd", O_WRONLY) == -1 && errno == EACCES);
	SAY(slurp("/etc/hosts") > 0 && strstr(buf, "127.0.0.1") && strstr(buf, "localhost"));
	SAY(slurp("/etc/resolv.conf") > 0 && strstr(buf, "nameserver "));
	SAY(slurp("/etc/nsswitch.conf") > 0 && strstr(buf, "hosts:"));
	struct servent *s = getservbyname("https", "tcp");
	SAY(s && ntohs(s->s_port) == 443);
	s = getservbyport(htons(22), "tcp");
	SAY(s && !strcmp(s->s_name, "ssh"));
	struct protoent *p = getprotobyname("udp");
	SAY(p && p->p_proto == 17);
	SAY(slurp("/etc/hostname") > 0 && slurp("/etc/os-release") > 0 && strstr(buf, "ID="));
	SAY(slurp("/etc/machine-id") == 33 && strspn(buf, "0123456789abcdef") == 32);
	char id[40];
	strcpy(id, buf);
	SAY(slurp("/etc/machine-id") == 33 && !strcmp(id, buf));
	SAY(slurp("/etc/shells") > 0 && strstr(buf, "/bin/sh"));
	SAY(slurp("/etc/mtab") > 0 && strstr(buf, " / "));
	SAY(slurp("/etc/ssl/certs/ca-certificates.crt") > 10000 && strstr(buf, "BEGIN CERTIFICATE"));
	SAY(slurp("/etc/ssl/openssl.cnf") >= 0);
	SAY(slurp("/usr/share/zoneinfo/Europe/Rome") > 100 && !memcmp(buf, "TZif", 4));
	SAY(slurp("/usr/share/zoneinfo/America/Argentina/Buenos_Aires") > 100 && !memcmp(buf, "TZif", 4));
	errno = 0;
	SAY(slurp("/usr/share/zoneinfo/No/Zone") == -1 && errno == ENOENT);
	SAY(slurp("/usr/share/zoneinfo/zone1970.tab") > 1000 && strstr(buf, "Europe/Rome"));
	SAY(stat("/usr/share/zoneinfo/Asia", &st) == 0 && S_ISDIR(st.st_mode));
	SAY(access("/usr/share/terminfo/x/xterm-256color", R_OK) == 0 || access("/lib/terminfo/x/xterm-256color", R_OK) == 0);
	SAY(stat("/var/log", &st) == 0 && S_ISDIR(st.st_mode) && stat("/var/tmp", &st) == 0 && S_ISDIR(st.st_mode));
	SAY(stat("/run", &st) == 0 && S_ISDIR(st.st_mode) && stat("/usr/share", &st) == 0);
	int fd = open("/var/tmp/orivon-proc-test", O_CREAT | O_WRONLY | O_TRUNC, 0600);
	SAY(fd >= 0 && write(fd, "x", 1) == 1);
	close(fd);
	SAY(slurp("/var/tmp/orivon-proc-test") == 1);
	unlink("/var/tmp/orivon-proc-test");
	return 0;
}
