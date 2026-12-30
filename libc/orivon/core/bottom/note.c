#include <orivon_note.h>
#include <stdint.h>

/* The number `syslog` prints a line by that nobody listens for, and its LOG_WARNING. Hosts have always had it. */
enum { PRINT = 0x4f01, WARNING = 4 };

long __orivon_raw(long number, long long a, long long b, long long c, long long d, long long e, long long f);

void __orivon_note(const char *line, size_t length) {
  (void)__orivon_raw(PRINT, (uintptr_t)line, (long long)length, WARNING, 0, 0, 0);
}
