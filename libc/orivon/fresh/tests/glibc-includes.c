// flags: -O2
// Headers that programs written for glibc take names through: <libintl.h> gives setlocale() when optimised, and
// <linux/joystick.h> is there, with no joystick to open.
// covers: f:open f:setlocale
#include <libintl.h>
#include <linux/joystick.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>

int main(void) {
	printf("locale: %s\n", setlocale(LC_ALL, "C"));
	printf("event size %d, axes %lx\n", (int)sizeof(struct js_event), (unsigned long)JSIOCGAXES);
	printf("no joystick: %d\n", open("/dev/input/js0", O_RDONLY) < 0 && errno == ENOENT);
	return 0;
}
