// What programs take for granted of Linux's headers: the parts of an IPv6 address, the numbers of a file's type, sysinfo.
// covers: f:fstat f:mkdir f:mkfifo f:stat
#include <dirent.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <unistd.h>

static void mode(const char *name, const struct stat *s) {
  printf("%s %o sock %d fifo %d dir %d reg %d chr %d\n", name, (unsigned)(s->st_mode & S_IFMT), S_ISSOCK(s->st_mode),
         S_ISFIFO(s->st_mode), S_ISDIR(s->st_mode), S_ISREG(s->st_mode), S_ISCHR(s->st_mode));
}

int main(void) {
  struct in6_addr a = IN6ADDR_LOOPBACK_INIT, any = IN6ADDR_ANY_INIT;
  printf("in6 %d %d %d %d\n", (int)sizeof a, a.s6_addr[15], a.s6_addr16[0], !memcmp(&a, &in6addr_loopback, sizeof a));
  printf("in6 any %u %u\n", any.s6_addr32[0], any.s6_addr32[3]);
  a.s6_addr32[0] = htonl(0x20010db8); a.s6_addr16[1] = htons(7);
  printf("in6 parts %x %x %x %x\n", a.s6_addr[0], a.s6_addr[1], a.s6_addr[3], a.s6_addr[15]);
  printf("types %o %o %o %o %o %o %o %o\n", S_IFMT, S_IFSOCK, S_IFLNK, S_IFREG, S_IFBLK, S_IFDIR, S_IFCHR, S_IFIFO);
  struct stat s;
  FILE *f = fopen("plain", "w"); fclose(f);
  if (!stat("plain", &s)) mode("file", &s), printf("iftodt %d\n", IFTODT(s.st_mode) == DT_REG);
  mkdir("sub", 0700); if (!stat("sub", &s)) mode("dir", &s);
  int p[2], so = socket(AF_INET, SOCK_STREAM, 0); pipe(p);
  if (!fstat(p[0], &s)) mode("pipe", &s);
  if (!fstat(so, &s)) mode("socket", &s);
  mkfifo("queue", 0600); if (!stat("queue", &s)) mode("fifo", &s);
  if (!stat("/dev/null", &s)) mode("null", &s);
  DIR *d = opendir(".");
  int fifo = 0, dir = 0;
  for (struct dirent *e; (e = readdir(d));) {
    if (!strcmp(e->d_name, "queue")) fifo = e->d_type == DT_FIFO;
    if (!strcmp(e->d_name, "sub")) dir = e->d_type == DT_DIR;
  }
  printf("entries %d %d\n", fifo, dir);
  struct sysinfo info;
  int r = sysinfo(&info);
  printf("sysinfo %d ram %d procs %d unit %d\n", r, info.totalram > 0, info.procs > 0, info.mem_unit > 0);
  return 0;
}
