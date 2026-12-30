// covers: f:sscanf
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysinfo.h>
#include <unistd.h>

#define SAY(x) printf("%s: %s\n", #x, (x) ? "yes" : "no")

static char buf[1 << 17];

static int slurp(const char *path)
{
	FILE *f = fopen(path, "r");
	if (!f) return -1;
	int n = fread(buf, 1, sizeof buf - 1, f);
	fclose(f);
	buf[n] = 0;
	return n;
}

static long field(const char *path, const char *name)
{
	if (slurp(path) < 0) return -1;
	char *at = strstr(buf, name);
	return at ? atol(at + strlen(name)) : -1;
}

static int count(const char *path, const char *start)
{
	int n = 0;
	if (slurp(path) < 0) return -1;
	for (char *line = buf; line && *line; line = strchr(line, '\n'), line = line ? line + 1 : 0)
		if (!strncmp(line, start, strlen(start))) n++;
	return n;
}

int main(void)
{
	int cpus = sysconf(_SC_NPROCESSORS_ONLN);
	SAY(count("/proc/cpuinfo", "processor") == cpus);
	SAY(count("/proc/stat", "cpu") == cpus + 1);
	SAY(field("/proc/stat", "btime ") > 1000000000);
	SAY(field("/proc/meminfo", "MemTotal:") > 1000 && field("/proc/meminfo", "MemFree:") > 0 && field("/proc/meminfo", "MemAvailable:") > 0 && field("/proc/meminfo", "SwapTotal:") >= 0);
	double up = 0, idle = 0, a, b, c;
	slurp("/proc/uptime");
	SAY(sscanf(buf, "%lf %lf", &up, &idle) == 2 && up > 0);
	int r, t, last;
	slurp("/proc/loadavg");
	SAY(sscanf(buf, "%lf %lf %lf %d/%d %d", &a, &b, &c, &r, &t, &last) == 6 && t >= 1);
	SAY(slurp("/proc/version") > 0 && !strncmp(buf, "Linux version ", 14));
	SAY(slurp("/proc/filesystems") > 0 && strstr(buf, "\tproc\n") && strstr(buf, "\ttmpfs\n"));
	SAY(slurp("/proc/sys/kernel/ostype") > 0 && !strcmp(buf, "Linux\n"));
	char host[256];
	gethostname(host, sizeof host);
	strcat(host, "\n");
	SAY(slurp("/proc/sys/kernel/hostname") > 0 && !strcmp(buf, host));
	SAY(slurp("/proc/sys/kernel/osrelease") > 0 && strchr(buf, '.'));
	SAY(slurp("/proc/sys/kernel/random/uuid") == 37 && buf[8] == '-' && buf[23] == '-');
	char one[40];
	strcpy(one, slurp("/proc/sys/kernel/random/boot_id") == 37 ? buf : "");
	SAY(*one && slurp("/proc/sys/kernel/random/boot_id") == 37 && !strcmp(one, buf));
	SAY(field("/proc/sys/kernel/pid_max", "") > 1000 && field("/proc/sys/vm/max_map_count", "") > 0);
	SAY(field("/proc/sys/vm/overcommit_memory", "") >= 0 && field("/proc/sys/fs/file-max", "") > 100);
	SAY(field("/proc/sys/net/core/somaxconn", "") >= 128 && field("/proc/sys/fs/inotify/max_user_watches", "") > 0);
	SAY(count("/proc/net/dev", "    lo:") == 1);
	SAY(slurp("/proc/net/route") > 0 && !strncmp(buf, "Iface", 5));
	SAY(slurp("/proc/net/tcp") > 0 && strstr(buf, "local_address") && slurp("/proc/net/unix") > 0);
	SAY(slurp("/sys/class/net/lo/address") == 18 && field("/sys/class/net/lo/mtu", "") == 65536 && field("/sys/class/net/lo/ifindex", "") == 1);
	SAY(slurp("/sys/devices/system/cpu/online") > 0 && atoi(buf) == 0);
	SAY(slurp("/sys/devices/system/cpu/possible") > 0 && slurp("/sys/devices/system/cpu/present") > 0);
	SAY(slurp("/sys/devices/system/cpu/cpu0/topology/core_id") > 0);
	SAY(field("/sys/devices/system/cpu/cpu0/cache/index0/coherency_line_size", "") > 0);
	DIR *d = opendir("/sys/class/net");
	struct dirent *e;
	int lo = 0;
	while (d && (e = readdir(d))) lo |= !strcmp(e->d_name, "lo");
	SAY(lo);
	return 0;
}
