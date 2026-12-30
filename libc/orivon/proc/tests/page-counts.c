// The pages /proc counts are the pages sysconf() answers, so a program that multiplies the two gets bytes.
// covers: f:sscanf
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static long long first(const char *path, const char *name) {
	FILE *f = fopen(path, "r");
	char line[256];
	long long value = -1;
	while (f && fgets(line, sizeof line, f))
		if (!strncmp(line, name, strlen(name))) { sscanf(line + strlen(name), "%lld", &value); break; }
	if (f) fclose(f);
	return value;
}

int main(void) {
	long long page = sysconf(_SC_PAGESIZE);
	long long free_bytes = first("/proc/vmstat", "nr_free_pages ") * page, mem_free = first("/proc/meminfo", "MemFree:") * 1024;
	// The two are read one after the other while memory moves.
	printf("nr_free_pages is MemFree: %d\n", mem_free > 0 && free_bytes > mem_free / 2 && free_bytes < mem_free * 2);
	printf("KernelPageSize %d, MMUPageSize %d\n", first("/proc/self/smaps", "KernelPageSize:") * 1024 == page, first("/proc/self/smaps", "MMUPageSize:") * 1024 == page);
	return 0;
}
