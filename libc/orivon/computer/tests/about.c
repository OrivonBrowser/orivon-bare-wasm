// What the computer says of itself, asked every way, and the answers agreeing with each other.
// covers: f:confstr f:getdomainname f:gethostid f:getpagesize b:21 b:22 b:23 b:26 b:27 p:/bin/sh p:/usr/bin/env
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <netdb.h>
#include <pthread.h>
#include <sched.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/param.h>
#include <sys/resource.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <unistd.h>

extern char **environ;
static long meminfo(const char *key) { FILE *f = fopen("/proc/meminfo", "r"); char l[128]; long v = -1; while (fgets(l, sizeof l, f)) if (!strncmp(l, key, strlen(key))) v = atol(l + strlen(key) + 1); fclose(f); return v; }
static int count_lines(const char *p, const char *prefix) { FILE *f = fopen(p, "r"); char l[512]; int n = 0; while (fgets(l, sizeof l, f)) if (!strncmp(l, prefix, strlen(prefix)) && (prefix[0] != 'c' || isdigit((unsigned char)l[3]))) n++; fclose(f); return n; }
static int first_line(const char *p, char *out, size_t n) { FILE *f = fopen(p, "r"); if (!f) return 0; int ok = fgets(out, n, f) != 0; fclose(f); out[strcspn(out, "\n")] = 0; return ok; }
static void *ask(void *a) { char h[256]; struct utsname u; for (int i = 0; i < 50; i++) if (gethostname(h, sizeof h) || uname(&u) || strcmp(h, u.nodename)) return (void *)1; return 0; }

static void run(char *const argv[]) {
  pid_t p; fflush(stdout);
  int r = posix_spawn(&p, argv[0], 0, 0, argv, environ), st = 0;
  if (!r) waitpid(p, &st, 0);
  printf(" spawned %d status %d\n", r, st);
}

int main(void) {
  char host[256], h2[256], line[512]; struct utsname u;
  printf("gethostname %d uname %d\n", gethostname(host, sizeof host), uname(&u));
  printf("nodename same %d sysname %s machine some %d release digits %d version some %d\n", !strcmp(host, u.nodename), u.sysname, u.machine[0] != 0, isdigit((unsigned char)u.release[0]) && strchr(u.release, '.') != 0, u.version[0] != 0);
  first_line("/proc/sys/kernel/hostname", h2, sizeof h2); printf("proc hostname %d\n", !strcmp(h2, host));
  first_line("/proc/sys/kernel/osrelease", h2, sizeof h2); printf("proc release %d\n", !strcmp(h2, u.release));
  first_line("/proc/sys/kernel/ostype", h2, sizeof h2); printf("proc ostype %d\n", !strcmp(h2, u.sysname));
  first_line("/etc/hostname", h2, sizeof h2); printf("etc hostname %d\n", !strcmp(h2, host));
  char v[512]; first_line("/proc/version", v, sizeof v); printf("proc version %d %d\n", !strncmp(v, "Linux version ", 14), strstr(v, u.release) != 0);
  errno = 0; int r = gethostname(h2, 1); printf("short name %d %d\n", r, errno == ENAMETOOLONG);
  errno = 0; r = gethostname(h2, strlen(host) + 1); printf("exact name %d %d\n", r, !strcmp(h2, host));
  struct addrinfo *ai = 0; printf("own name resolves %d\n", getaddrinfo(host, 0, 0, &ai) == 0); if (ai) freeaddrinfo(ai);
  errno = 0; r = sethostname("x", 1); printf("sethostname %d %d\n", r, errno == EPERM);
  errno = 0; r = setdomainname("x", 1); printf("setdomainname %d %d\n", r, errno == EPERM);
  char dom[256] = "zz"; r = getdomainname(dom, sizeof dom); printf("getdomainname %d some %d same %d\n", r, dom[0] != 0, !strcmp(dom, u.domainname));
  pthread_t t[4]; int bad = 0; for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, ask, 0); for (int i = 0; i < 4; i++) { void *x; pthread_join(t[i], &x); bad += x != 0; } printf("threads bad %d\n", bad);
  long id = gethostid(); printf("hostid same %d fits %d set %d\n", gethostid() == id, id >= INT32_MIN && id <= UINT32_MAX, id != -1);

  int nproc = sysconf(_SC_NPROCESSORS_ONLN), conf = sysconf(_SC_NPROCESSORS_CONF);
  cpu_set_t set; CPU_ZERO(&set); sched_getaffinity(0, sizeof set, &set);
  printf("processors some %d conf>=onln %d get_nprocs %d %d affinity %d cpuinfo %d stat %d\n", nproc >= 1, conf >= nproc, get_nprocs() == nproc, get_nprocs_conf() == conf, CPU_COUNT(&set) == nproc, count_lines("/proc/cpuinfo", "processor") == nproc, count_lines("/proc/stat", "cpu") == nproc);
  cpu_set_t one; CPU_ZERO(&one); CPU_SET(0, &one); printf("setaffinity %d\n", sched_setaffinity(0, sizeof one, &one)); printf("cpu below %d\n", sched_getcpu() >= 0 && sched_getcpu() < conf);
  first_line("/sys/devices/system/cpu/online", h2, sizeof h2); char want[32]; snprintf(want, sizeof want, nproc > 1 ? "0-%d" : "0", nproc - 1); printf("sys online %d\n", !strcmp(h2, want));

  long page = sysconf(_SC_PAGESIZE);
  printf("page agree %d %d %d %d power %d\n", page == getpagesize(), (unsigned long)page == getauxval(AT_PAGESZ), page == sysconf(_SC_PAGE_SIZE), 1, (page & (page - 1)) == 0);
  struct sysinfo si; sysinfo(&si);
  long long total = (long long)si.totalram * si.mem_unit, pages = (long long)sysconf(_SC_PHYS_PAGES) * page;
  long long avail = (long long)sysconf(_SC_AVPHYS_PAGES) * page;
  printf("memory some %d sysinfo~sysconf %d meminfo %d avail<=total %d free<=total %d\n", total >= (1LL << 28), llabs(total - pages) < (1 << 24), llabs(total - meminfo("MemTotal") * 1024LL) < (1 << 24), avail <= total, si.freeram <= si.totalram);
  printf("uptime %d load %d procs %d get_phys %d\n", si.uptime >= 0, si.loads[0] < (100UL << 16), si.procs >= 1, get_phys_pages() == sysconf(_SC_PHYS_PAGES));
  double load[3]; printf("getloadavg %d\n", getloadavg(load, 3));

  printf("clock ticks %d open %d args %d hostmax %d login %d\n", sysconf(_SC_CLK_TCK) == 100, sysconf(_SC_OPEN_MAX) >= 64, sysconf(_SC_ARG_MAX) >= 4096, sysconf(_SC_HOST_NAME_MAX) >= (long)strlen(host), sysconf(_SC_LOGIN_NAME_MAX) >= 8);
  printf("version %ld threads %d stack %d ngroups %d tty %d\n", sysconf(_SC_VERSION), sysconf(_SC_THREADS) > 0, sysconf(_SC_THREAD_STACK_MIN) >= 2048, sysconf(_SC_NGROUPS_MAX) >= 32, sysconf(_SC_TTY_NAME_MAX) >= 9);
  errno = 0; long bogus = sysconf(100000); printf("unknown %ld %d\n", bogus, errno == EINVAL);
  printf("auxv %d %d %d uid %d secure %lu clk %lu random %d execfn %d\n", getauxval(AT_PAGESZ) != 0, getauxval(AT_HWCAP) == getauxval(AT_HWCAP), getauxval(AT_PLATFORM) == 0 || strlen((char *)getauxval(AT_PLATFORM)) > 0, getauxval(AT_UID) == (unsigned long)getuid(), getauxval(AT_SECURE), getauxval(AT_CLKTCK) == 100 ? 1UL : 0UL, getauxval(AT_RANDOM) != 0, getauxval(AT_EXECFN) != 0);
  errno = 0; unsigned long nothing = getauxval(12345); printf("auxv unknown %lu %d\n", nothing, errno == ENOENT);

  size_t need = confstr(_CS_PATH, 0, 0); char cs[256]; size_t got = confstr(_CS_PATH, cs, sizeof cs);
  printf("confstr %d %d %d %d\n", need > 1, got == need, strlen(cs) + 1 == need, strstr(cs, "/bin") != 0);
  char tiny[3] = "zz"; printf("confstr short %d %d\n", confstr(_CS_PATH, tiny, 3) == need, strlen(tiny) == 2);
  errno = 0; got = confstr(100000, cs, sizeof cs); printf("confstr unknown %zu %d\n", got, errno == EINVAL);
  errno = 0; got = confstr(_CS_GNU_LIBC_VERSION, cs, sizeof cs); printf("libc version ok %d\n", got > 0 || errno == EINVAL);

  struct rusage ru; getrusage(RUSAGE_SELF, &ru); long before = ru.ru_maxrss;
  size_t big = 64 << 20; char *m = malloc(big); memset(m, 1, big); __asm__ volatile("" : : "r"(m) : "memory"); getrusage(RUSAGE_SELF, &ru);
  printf("maxrss grew %d by about %d\n", ru.ru_maxrss > before, ru.ru_maxrss - before > 16 * 1024);
  printf("times %d %d\n", ru.ru_utime.tv_sec >= 0, ru.ru_stime.tv_sec >= 0);
  free(m); getrusage(RUSAGE_SELF, &ru); printf("maxrss stays %d\n", ru.ru_maxrss - before > 16 * 1024);
  int a = getrusage(RUSAGE_THREAD, &ru), b = getrusage(RUSAGE_CHILDREN, &ru); errno = 0; int c = getrusage(99, &ru), why = errno;
  printf("thread %d children %d bad %d %d\n", a, b, c, why == EINVAL);
  CPU_ZERO(&set); for (int i = 0; i < nproc; i++) CPU_SET(i, &set); sched_setaffinity(0, sizeof set, &set);
  setenv("PATH", "/usr/bin:/bin", 1);

  char *a1[] = {"/bin/sh", "-c", "echo sh says $((6*7))", 0}; printf("sh"); run(a1);
  setenv("MARK", "seen", 1);
  char *a2[] = {"/usr/bin/env", "sh", "-c", "echo env ran $MARK", 0}; printf("env"); run(a2);
  char *a3[] = {"/usr/bin/env", "no-such-program", 0}; printf("env missing"); run(a3);
  printf("system %d\n", system("exit 3") >> 8);
  FILE *p = popen("echo through popen; uname -s", "r"); while (p && fgets(line, sizeof line, p)) printf("popen %s", line); pclose(p);
  p = popen("df / | tail -1", "r"); printf("df %d\n", p && fgets(line, sizeof line, p) && strchr(line, '/') != 0); pclose(p);
  p = popen("ps -o pid,comm 2>/dev/null | head -1", "r"); printf("ps header %d\n", p && fgets(line, sizeof line, p) && strstr(line, "PID") != 0); pclose(p);
  return 0;
}
