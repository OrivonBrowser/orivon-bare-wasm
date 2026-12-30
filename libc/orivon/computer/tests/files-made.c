// The system's files read every way a program reads one, and parsed as the tools do: the same facts as on a Linux of this user.
// covers: p:/proc/mounts p:/proc/net/route p:/sys/class/net p:/etc/passwd p:/etc/hosts p:/etc/services p:/etc/os-release p:/etc/resolv.conf p:/etc/localtime p:/usr/share/zoneinfo/Europe/Rome p:/etc/machine-id p:/usr/share/fonts p:/etc/ssl/certs/ca-certificates.crt
// covers: f:getmntent f:getmntent_r
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <mntent.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pwd.h>
#include <resolv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>

static char all[1 << 20];
static long slurp(const char *p) { int fd = open(p, O_RDONLY); if (fd < 0) return -1; long n = 0, r; while ((r = read(fd, all + n, sizeof all - 1 - n)) > 0) n += r; close(fd); all[n] = 0; return r < 0 ? -1 : n; }

/* The file read whole, a byte at a time, with pread in pieces and after a seek back must be the same bytes. */
static void same(const char *p, int proc) {
  long n = slurp(p);
  if (n < 0) { printf("%s: %s\n", p, errno == ENOENT ? "ENOENT" : "error"); return; }
  char *copy = malloc(n + 1); memcpy(copy, all, n + 1);
  int fd = open(p, O_RDONLY), bad = 0; char c; long i = 0;
  while (read(fd, &c, 1) == 1) { if (i >= n || c != copy[i]) { bad |= 1; break; } i++; }
  if (i != n) bad |= 2;
  for (long at = n > 100 ? n - 100 : 0; at >= 0 && n; at = at >= 37 ? at - 37 : -1) { char b[11]; long r = pread(fd, b, 11, at); long want = n - at < 11 ? n - at : 11; if (r != want || memcmp(b, copy + at, r)) { bad |= 4; break; } if (at < 37) break; }
  if (pread(fd, &c, 1, n) != 0 || pread(fd, &c, 1, n + 100000) != 0) bad |= 8;
  if (lseek(fd, 0, SEEK_SET) != 0 || read(fd, &c, 1) != (n ? 1 : 0)) bad |= 16;
  struct stat s; fstat(fd, &s);
  if (!S_ISREG(s.st_mode) || (proc == 1 && s.st_size != 0) || (proc == 0 && s.st_size != n) || (proc == 2 && s.st_size != 4096)) bad |= 32;
  FILE *f = fopen(p, "r"); long total = 0; size_t r; char chunk[13]; while ((r = fread(chunk, 1, sizeof chunk, f)) > 0) total += r; fclose(f); if (total != n) bad |= 64;
  int wr = open(p, O_WRONLY); int we = wr < 0 ? errno : 0; if (wr >= 0) close(wr);
  printf("%s: bad %d some %d write %s\n", p, bad, n > 0, we == EACCES ? "EACCES" : we == 0 ? "opens" : strerror(we));
  close(fd); free(copy);
}

static int has_line(const char *p, const char *line) { slurp(p); size_t l = strlen(line); for (char *s = all; s; s = strchr(s, '\n'), s = s ? s + 1 : 0) if (!strncmp(s, line, l)) return 1; return 0; }

int main(void) {
  same("/proc/mounts", 1); same("/proc/net/route", 1); same("/etc/passwd", 0); same("/etc/hosts", 0); same("/etc/services", 0);
  same("/etc/os-release", 0); same("/etc/resolv.conf", 0); same("/etc/localtime", 0); same("/usr/share/zoneinfo/Europe/Rome", 0);
  same("/etc/machine-id", 0); same("/etc/ssl/certs/ca-certificates.crt", 0); same("/sys/class/net/lo/address", 2); same("/sys/class/net/lo/mtu", 2);
  struct stat s;
  printf("mounts is a link %d\n", lstat("/etc/mtab", &s) == 0);

  /* Mounts, with both readers, and df's way: statvfs of each. */
  FILE *m = setmntent("/proc/mounts", "r"); struct mntent *e; int root = 0, proc = 0, sys = 0, shm = 0, dev = 0, bad = 0;
  while ((e = getmntent(m))) { struct statvfs v; if (statvfs(e->mnt_dir, &v)) bad++; root |= !strcmp(e->mnt_dir, "/"); proc |= !strcmp(e->mnt_type, "proc") && !strcmp(e->mnt_dir, "/proc"); sys |= !strcmp(e->mnt_type, "sysfs"); shm |= !strcmp(e->mnt_dir, "/dev/shm"); dev |= !strcmp(e->mnt_dir, "/dev"); }
  endmntent(m);
  printf("getmntent root %d proc %d sys %d shm %d dev %d statvfs failed %d\n", root, proc, sys, shm, dev, bad);
  m = setmntent("/proc/mounts", "r"); struct mntent me; char buf[512]; int count = 0, has_opts = 1;
  while (getmntent_r(m, &me, buf, sizeof buf)) { count++; has_opts &= hasmntopt(&me, "rw") || hasmntopt(&me, "ro"); }
  printf("getmntent_r some %d opts %d\n", count >= 3, has_opts);
  rewind(m); printf("short buffer %d\n", getmntent_r(m, &me, buf, 8) == 0 || strlen(me.mnt_fsname) < 8); endmntent(m);

  /* Routes and cards. */
  slurp("/proc/net/route"); char ifn[32]; unsigned long dest, gw; int def = 0; char *line = strchr(all, '\n');
  while (line && sscanf(line + 1, "%31s %lx %lx", ifn, &dest, &gw) == 3) { def |= dest == 0; line = strchr(line + 1, '\n'); }
  printf("default route %d header %d\n", def, !strncmp(all, "Iface\tDestination\tGateway", 25));
  DIR *d = opendir("/sys/class/net"); struct dirent *de; int cards = 0, lo = 0, eth = 0;
  while ((de = readdir(d))) if (de->d_name[0] != '.') { cards++; lo |= !strcmp(de->d_name, "lo"); eth |= !strncmp(de->d_name, "e", 1); char path[300]; snprintf(path, sizeof path, "/sys/class/net/%s/address", de->d_name); unsigned a[6]; long n = slurp(path); if (n != 18 || sscanf(all, "%x:%x:%x:%x:%x:%x", a, a + 1, a + 2, a + 3, a + 4, a + 5) != 6) printf("bad address %s\n", de->d_name); snprintf(path, sizeof path, "/sys/class/net/%s/ifindex", de->d_name); slurp(path); if ((unsigned)atoi(all) != if_nametoindex(de->d_name)) printf("index differs %s: %s %u\n", de->d_name, all, if_nametoindex(de->d_name)); }
  closedir(d);
  printf("cards lo %d other %d\n", lo, cards > 1);
  slurp("/sys/class/net/lo/address"); printf("lo %s", all); slurp("/sys/class/net/lo/mtu"); printf("lo mtu %s", all);
  printf("through %d\n", stat("/sys/class/net/lo", &s) == 0 && S_ISDIR(s.st_mode));
  long gone = slurp("/sys/class/net/nope/mtu"); int why = errno; printf("missing %ld %d\n", gone, why == ENOENT);

  /* Accounts, names and services through the library. */
  struct passwd *pw = getpwnam("root"); printf("root %d %s\n", pw && pw->pw_uid == 0, pw->pw_dir);
  pw = getpwuid(getuid()); printf("self %d %d\n", pw != 0, pw && pw->pw_dir[0] == '/');
  struct hostent *h = gethostbyname("localhost"); printf("localhost %s\n", h ? inet_ntoa(*(struct in_addr *)h->h_addr_list[0]) : "?");
  printf("hosts line %d\n", has_line("/etc/hosts", "127.0.0.1"));
  struct servent *se = getservbyname("http", "tcp"); printf("http %d\n", se ? ntohs(se->s_port) : -1);
  se = getservbyport(htons(443), "tcp"); printf("443 %s\n", se ? se->s_name : "?");
  struct protoent *pe = getprotobyname("tcp"); printf("tcp %d\n", pe ? pe->p_proto : -1);
  res_init(); printf("resolver %d\n", _res.nscount >= 1 && _res.nsaddr_list[0].sin_port == htons(53));
  slurp("/etc/os-release"); printf("os-release id %d name %d\n", strstr(all, "\nID=") != 0 || !strncmp(all, "ID=", 3), strstr(all, "NAME=") != 0);
  long n = slurp("/etc/machine-id"); int hex = 0; for (long i = 0; i < n - 1; i++) hex += isxdigit((unsigned char)all[i]) != 0; printf("machine-id %ld %d\n", n, hex);
  char id[64]; strncpy(id, all, 63); slurp("/etc/machine-id"); printf("same id %d\n", !strncmp(id, all, 32));
  n = slurp("/etc/ssl/certs/ca-certificates.crt"); int certs = 0, ends = 0; for (char *c = all; (c = strstr(c, "-----BEGIN CERTIFICATE-----")); c++) certs++; for (char *c = all; (c = strstr(c, "-----END CERTIFICATE-----")); c++) ends++; printf("certificates %d paired %d\n", certs > 50, certs == ends);

  /* Time zones: the made file of one, read by the library. */
  setenv("TZ", "Europe/Rome", 1); tzset();
  struct { const char *what; time_t t; } at[] = {{"jan2024", 1705000000}, {"jul2024", 1720000000}, {"jan1970", 100000}, {"jul1985", 489000000}, {"jan2037", 2115000000}, {"jul2030", 1909000000}, {"before-switch", 1711846799}, {"after-switch", 1711846800}};
  for (int i = 0; i < 8; i++) { struct tm tm; localtime_r(&at[i].t, &tm); printf("rome %s %02d:%02d %ld %s %d\n", at[i].what, tm.tm_hour, tm.tm_min, tm.tm_gmtoff, tm.tm_zone, tm.tm_isdst); struct tm back = tm; printf(" back %d\n", mktime(&back) == at[i].t); }
  setenv("TZ", "UTC", 1); tzset(); struct tm tm; time_t t = 0; localtime_r(&t, &tm); printf("utc %d %ld\n", tm.tm_hour, tm.tm_gmtoff);
  unsetenv("TZ"); tzset(); t = 1705000000; localtime_r(&t, &tm); printf("local in range %d\n", tm.tm_gmtoff >= -43200 && tm.tm_gmtoff <= 50400);
  slurp("/usr/share/zoneinfo/Europe/Rome"); printf("tzif %.4s\n", all);
  printf("zone folder %d\n", stat("/usr/share/zoneinfo/Europe", &s) == 0 && S_ISDIR(s.st_mode));

  /* Fonts: a folder to walk, with a TrueType file. */
  int fonts = 0, ttf = 0; const char *dirs[] = {"/usr/share/fonts", "/usr/share/fonts/truetype", "/usr/share/fonts/truetype/dejavu"};
  for (int k = 0; k < 3; k++) { d = opendir(dirs[k]); if (!d) continue; while ((de = readdir(d))) if (strstr(de->d_name, ".ttf")) { char path[400]; snprintf(path, sizeof path, "%s/%s", dirs[k], de->d_name); int fd = open(path, O_RDONLY); unsigned char mg[4] = {0}; read(fd, mg, 4); fstat(fd, &s); unsigned char *map = mmap(0, s.st_size, PROT_READ, MAP_PRIVATE, fd, 0); fonts++; ttf += mg[1] == 1 && map != MAP_FAILED && map[1] == 1 && s.st_size > 10000; close(fd); } closedir(d); }
  printf("fonts %d all ttf %d\n", fonts > 0, fonts == ttf);
  return 0;
}
