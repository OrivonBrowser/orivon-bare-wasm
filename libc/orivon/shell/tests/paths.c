// The files and programs of the system a program expects at their usual paths, where the site ships none.
// covers: p:/bin/sh p:/usr/bin/env p:/etc/ssl/certs/ca-certificates.crt p:/etc/passwd p:/etc/hosts p:/etc/services p:/etc/os-release p:/etc/resolv.conf p:/etc/localtime p:/usr/share/zoneinfo/Europe/Rome p:/etc/machine-id p:/usr/share/fonts
// limit: 180
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <pwd.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;
static char buf[1 << 20];

static int slurp(const char *p) {
  int fd = open(p, O_RDONLY);
  if (fd < 0) return -1;
  int n = 0, r;
  while (n < (int)sizeof buf - 1 && (r = read(fd, buf + n, sizeof buf - 1 - n)) > 0) n += r;
  close(fd);
  buf[n] = 0;
  return n;
}
static void refused(const char *p) {
  int fd = open(p, O_WRONLY);
  int e = errno;
  if (fd >= 0) close(fd);
  printf("%s writable %d errno %s\n", p, fd >= 0, fd >= 0 ? "-" : e == EACCES ? "EACCES" : strerror(e));
  fd = open(p, O_WRONLY | O_APPEND);
  if (fd >= 0) close(fd);
  printf("%s appendable %d\n", p, fd >= 0);
}
static int run(char *const argv[]) {
  pid_t pid;
  int st = 0;
  fflush(stdout);
  if (posix_spawn(&pid, argv[0], NULL, NULL, argv, environ)) return -1;
  waitpid(pid, &st, 0);
  return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

int main(void) {
  struct stat sb;
  printf("sh: %d exec %d\n", stat("/bin/sh", &sb), access("/bin/sh", X_OK));
  char *sh[] = {"/bin/sh", "-c", "x=1; echo sh says $((x+2)); exit 7", NULL};
  printf("sh status %d\n", run(sh));
  setenv("PATHS_VAR", "from-env", 1);
  char *env[] = {"/usr/bin/env", "sh", "-c", "echo env ran $PATHS_VAR", NULL};
  printf("env status %d\n", run(env));
  char *env2[] = {"/usr/bin/env", "-i", "ONLY=1", "/bin/sh", "-c", "echo only=$ONLY var=$PATHS_VAR", NULL};
  printf("env -i status %d\n", run(env2));

  int n = slurp("/etc/ssl/certs/ca-certificates.crt"), certs = 0, ends = 0;
  for (char *p = buf; n > 0 && (p = strstr(p, "-----BEGIN CERTIFICATE-----\n")); p++) certs++;
  for (char *p = buf; n > 0 && (p = strstr(p, "-----END CERTIFICATE-----")); p++) ends++;
  printf("certs: many %d paired %d\n", certs > 50, certs == ends);

  struct passwd *me = getpwuid(getuid()), *root = getpwnam("root");
  printf("passwd: me %d has home %d shell %d root uid %d\n", me != NULL, me && me->pw_dir[0] == '/', me && me->pw_shell[0] == '/', root ? (int)root->pw_uid : -1);
  refused("/etc/passwd");

  n = slurp("/etc/hosts");
  printf("hosts: localhost %d\n", n > 0 && strstr(buf, "127.0.0.1") && strstr(buf, "localhost"));
  struct hostent *h = gethostbyname("localhost");
  printf("localhost -> %s\n", h ? inet_ntoa(*(struct in_addr *)h->h_addr_list[0]) : "none");
  refused("/etc/hosts");

  struct servent *s = getservbyname("http", "tcp");
  printf("http %d", s ? ntohs(s->s_port) : -1);
  s = getservbyname("https", "tcp");
  printf(" https %d", s ? ntohs(s->s_port) : -1);
  s = getservbyport(htons(22), "tcp");
  printf(" port22 %s\n", s ? s->s_name : "none");
  refused("/etc/services");

  n = slurp("/etc/os-release");
  int named = 0;
  for (char *p = buf; n > 0 && p; p = strchr(p, '\n'), p = p ? p + 1 : 0)
    if (!strncmp(p, "ID=", 3) || !strncmp(p, "NAME=", 5)) named++;
  printf("os-release: ID and NAME %d\n", named >= 2);
  refused("/etc/os-release");

  n = slurp("/etc/resolv.conf");
  printf("resolv.conf: nameserver line %d\n", n > 0 && strstr(buf, "nameserver ") != NULL);

  n = slurp("/etc/localtime");
  printf("localtime: TZif %d\n", n > 44 && !memcmp(buf, "TZif", 4));
  n = slurp("/usr/share/zoneinfo/Europe/Rome");
  printf("Rome: TZif %d\n", n > 44 && !memcmp(buf, "TZif", 4));
  setenv("TZ", "Europe/Rome", 1);
  tzset();
  time_t t = 0;
  struct tm *tm = localtime(&t);
  printf("Rome 1970: hour %d dst %d %s\n", tm->tm_hour, tm->tm_isdst, tm->tm_zone);
  t = 1720000000; // 3 July 2024
  tm = localtime(&t);
  printf("Rome 2024: hour %d dst %d %s off %ld\n", tm->tm_hour, tm->tm_isdst, tm->tm_zone, tm->tm_gmtoff);
  struct tm wall = {.tm_year = 124, .tm_mon = 0, .tm_mday = 1, .tm_hour = 12, .tm_isdst = -1};
  printf("Rome noon 1 Jan 2024 = %lld\n", (long long)mktime(&wall));

  n = slurp("/etc/machine-id");
  int hex = 0;
  while (hex < n && isxdigit((unsigned char)buf[hex])) hex++;
  printf("machine-id: %d hex, newline %d\n", hex, hex < n && buf[hex] == '\n');
  char first[64];
  snprintf(first, sizeof first, "%s", buf);
  slurp("/etc/machine-id");
  printf("machine-id stays %d\n", !strcmp(first, buf));

  DIR *d = opendir("/usr/share/fonts");
  int entries = 0;
  struct dirent *de;
  while (d && (de = readdir(d))) entries += de->d_name[0] != '.';
  if (d) closedir(d);
  printf("fonts: folder %d has something %d\n", d != NULL, entries > 0);
  return 0;
}
