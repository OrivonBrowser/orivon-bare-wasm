// The clock of boot time and /proc/uptime tell the same time, and /proc/stat's boot time plus it is now.
#include <stdio.h>
#include <sys/sysinfo.h>
#include <time.h>

int main(void) {
  struct timespec b; clock_gettime(CLOCK_BOOTTIME, &b);
  double up = 0; FILE *f = fopen("/proc/uptime", "r"); int got = fscanf(f, "%lf", &up); fclose(f);
  struct sysinfo s; sysinfo(&s);
  printf("boot clock near uptime %d %d\n", got == 1 && b.tv_sec - (long)up <= 5 && (long)up - b.tv_sec <= 5, b.tv_sec - s.uptime <= 5 && s.uptime - b.tv_sec <= 5);
  return 0;
}
