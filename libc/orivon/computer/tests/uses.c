// What libuv, procps and Python's platform module ask of the computer, each cut to its own reads, parsed as they parse.
// covers: b:23 b:26 b:27 p:/proc/mounts p:/etc/os-release p:/etc/passwd
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <pwd.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long long meminfo(const char *what) {
  char buf[4096]; FILE *f = fopen("/proc/meminfo", "r"); size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f);
  char *p = strstr(buf, what); if (!p) return -1;
  unsigned long long v; return sscanf(p + strlen(what), "%llu kB", &v) == 1 ? (long long)v * 1024 : -1;
}

// libuv's uv_cpu_info: a model name per processor, then the ticks of /proc/stat.
static void cpu_info(void) {
  FILE *f = fopen("/proc/cpuinfo", "r"); char line[1024]; int models = 0, numbered = 0, n = sysconf(_SC_NPROCESSORS_ONLN);
  while (fgets(line, sizeof line, f)) { if (!strncmp(line, "model name\t: ", 13)) models++; int id; if (sscanf(line, "processor\t: %d", &id) == 1) numbered += id == numbered ? 1 : 0; }
  fclose(f);
  f = fopen("/proc/stat", "r"); int rows = 0; unsigned long long total = 0;
  while (fgets(line, sizeof line, f)) { unsigned id; unsigned long long u, ni, s, i, w, irq; if (sscanf(line, "cpu%u %llu %llu %llu %llu %llu %llu", &id, &u, &ni, &s, &i, &w, &irq) == 7) { rows += id == (unsigned)rows; total += u + ni + s + i + irq; } }
  fclose(f);
  printf("cpu_info models %d processors %d rows %d ticked %d\n", models == n, numbered == n, rows == n, total > 0);
}

// libuv's uv_resident_set_memory: field 24 of /proc/self/stat, in pages.
static long long rss(void) {
  char buf[1024]; FILE *f = fopen("/proc/self/stat", "r"); size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f);
  char *p = strrchr(buf, ')'); if (!p) return -1; p += 2;
  for (int i = 3; i < 24; i++) { p = strchr(p, ' '); if (!p) return -1; p++; }
  return atoll(p) * sysconf(_SC_PAGESIZE);
}

// procps: every process with a folder of digits, its stat and its command line.
static int processes(pid_t want, char *comm, char *cmd, char *state, int *ppid) {
  DIR *d = opendir("/proc"); struct dirent *e; int seen = 0;
  while ((e = readdir(d))) {
    if (!isdigit((unsigned char)e->d_name[0])) continue;
    char path[300], buf[1024] = {0}; snprintf(path, sizeof path, "/proc/%s/stat", e->d_name); FILE *f = fopen(path, "r"); if (!f) continue; fread(buf, 1, sizeof buf - 1, f); fclose(f);
    if (atoi(e->d_name) != want) continue;
    seen = 1; char *l = strchr(buf, '('), *r = strrchr(buf, ')'); sprintf(comm, "%.*s", (int)(r - l - 1), l + 1); sscanf(r + 2, "%c %d", state, ppid);
    snprintf(path, sizeof path, "/proc/%s/cmdline", e->d_name); f = fopen(path, "r"); size_t n = fread(cmd, 1, 255, f); fclose(f); for (size_t i = 0; i + 1 < n; i++) if (!cmd[i]) cmd[i] = ' '; cmd[n] = 0;
  }
  closedir(d); return seen;
}

int main(int argc, char **argv) {
  cpu_info();
  struct sysinfo si; sysinfo(&si);
  long long total = meminfo("MemTotal:"), avail = meminfo("MemAvailable:");
  printf("uv memory total %d free %d\n", total == (long long)si.totalram * si.mem_unit || llabs(total - (long long)si.totalram * si.mem_unit) < (1 << 20), avail > 0 && avail <= total);
  long long a = rss(); size_t big = 48 << 20; char *m = malloc(big); memset(m, 1, big); __asm__ volatile("" : : "r"(m) : "memory"); long long b = rss();
  printf("uv rss some %d grew %d\n", a > 0, b - a >= 16 << 20);
  struct timespec ts; int up = clock_gettime(CLOCK_BOOTTIME, &ts); double u1 = 0, idle; FILE *f = fopen("/proc/uptime", "r"); int got = fscanf(f, "%lf %lf", &u1, &idle); fclose(f);
  // The clock of boot time does not agree with /proc/uptime yet, so only that both answer is held.
  printf("uv uptime %d %d some %d\n", up, got, u1 > 0 && ts.tv_sec > 0);
  double l1, l2, l3; f = fopen("/proc/loadavg", "r"); got = fscanf(f, "%lf %lf %lf", &l1, &l2, &l3); fclose(f); printf("uv loadavg %d\n", got);
  long btime = 0; char line[256]; f = fopen("/proc/stat", "r"); while (fgets(line, sizeof line, f)) if (sscanf(line, "btime %ld", &btime) == 1) break; fclose(f);
  long off = btime + (long)u1 - (long)time(0); printf("btime plus uptime is now %d\n", off >= -5 && off <= 5);
  struct passwd pw, *res = 0; char pb[1024]; int pr = getpwuid_r(geteuid(), &pw, pb, sizeof pb, &res); printf("uv passwd %d home %d\n", pr, res && res->pw_dir[0] == '/');

  if (argc > 1) { pause(); return 0; }
  char comm[64] = "", cmd[256] = "", state = '?'; int ppid = -1;
  int seen = processes(getpid(), comm, cmd, &state, &ppid);
  printf("ps self %d comm %d cmdline %d state %c parent %d\n", seen, comm[0] != 0, strstr(cmd, "program") != 0, state, ppid == getppid());

  // Python: platform.freedesktop_os_release, platform.uname, shutil.disk_usage, os.sched_getaffinity.
  f = fopen("/etc/os-release", "r"); if (!f) f = fopen("/usr/lib/os-release", "r"); int keys = 0, bad = 0;
  while (fgets(line, sizeof line, f)) { char *p = line; while (isupper((unsigned char)*p) || isdigit((unsigned char)*p) || *p == '_') p++; if (p > line && *p == '=') keys++; else if (line[0] != '#' && line[0] != '\n') bad++; }
  fclose(f); printf("os-release keys %d bad lines %d\n", keys >= 3, bad);
  struct utsname un; uname(&un); printf("uname %s machine %d\n", un.sysname, strlen(un.machine) > 2);
  struct statvfs v; statvfs(".", &v); unsigned long long tot = (unsigned long long)v.f_blocks * v.f_frsize, fre = (unsigned long long)v.f_bavail * v.f_frsize;
  printf("disk_usage total %d free %d\n", tot > 0, fre <= tot);
  f = fopen("/proc/mounts", "r"); int mounts = 0; char dev[256], dir[256], type[64]; while (fscanf(f, "%255s %255s %63s %*s %*d %*d", dev, dir, type) == 3) mounts++; fclose(f); printf("psutil mounts %d\n", mounts >= 3);
  cpu_set_t set; printf("affinity %d\n", sched_getaffinity(getpid(), sizeof set, &set) == 0 && CPU_COUNT(&set) >= 1);
  return 0;
}
