// The "instant" crate takes this processor for a page's JavaScript and asks it for performance.now(): milliseconds on a clock
// that only goes on. Linked after everything else, so a program's own function of that name is the one it gets.
#include <time.h>
double now(void) {
	struct timespec at;
	clock_gettime(CLOCK_MONOTONIC, &at);
	return at.tv_sec * 1e3 + at.tv_nsec / 1e6;
}
