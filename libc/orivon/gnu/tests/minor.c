// What a program sees in small places: the texts of unknown errors, errno after a number that is none, null pointers in printf, an ignored
// signal with SA_RESETHAND, the descriptors a spawn's actions refuse.
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <wchar.h>

int main(void)
{
	char t[64], *end;
	printf("%s; %s; %s\n", strerror(0), strerror(ENOENT), strerror(EPERM));
	printf("%s\n", strerror(-1));
	printf("%s\n", strerror(9999));
	errno = 4321;
	printf("%m\n");
	int r = __xpg_strerror_r(9999, t, sizeof t);
	printf("%s %s\n", t, r == 0 || r == EINVAL ? "said" : "refused");
	static const char *none[] = { "", "x", "  ", "-", "+x", "." };
	for (int i = 0; i < 6; i++) {
		errno = 0;
		long l = strtol(none[i], &end, 10);
		printf("%ld %d %d", l, errno, end == none[i]);
		l = strtoul(none[i], &end, 0);
		printf(" %ld %d %d", l, errno, end == none[i]);
		double d = strtod(none[i], &end);
		printf(" %g %d %d", d, errno, end == none[i]);
		wchar_t w[8];
		mbstowcs(w, none[i], 8);
		wchar_t *stop;
		l = wcstol(w, &stop, 10);
		printf(" %ld %d %d", l, errno, stop == w);
		d = wcstod(w, &stop);
		printf(" %g %d %d\n", d, errno, stop == w);
	}
	errno = 0;
	long l = strtol("5", &end, 99);
	printf("%ld %s", l, strerrorname_np(errno));
	errno = 0;
	l = strtol("99999999999999999999999", &end, 10);
	printf(" %d %s\n", l == __LONG_MAX__, strerrorname_np(errno));
	void *volatile null = 0;
	printf("[%p] [%10p] [%-8p] [%p] [%12p]\n", null, null, null, (void *)0x1f, (void *)0xabc);
	wchar_t w[64];
	r = swprintf(w, 64, L"[%p] [%12p] [%-9p] [%p]", (void *)0x1234, (void *)0xab, (void *)0xab, null);
	printf("%d ", r);
	printf("%ls\n", w);

	struct sigaction act, now;
	memset(&act, 0, sizeof act);
	act.sa_handler = SIG_IGN;
	act.sa_flags = SA_RESETHAND;
	sigaction(SIGUSR1, &act, 0);
	raise(SIGUSR1);
	raise(SIGUSR1);
	sigaction(SIGUSR1, 0, &now);
	printf("still ignored %d\n", now.sa_handler == SIG_IGN);

	posix_spawn_file_actions_t a;
	posix_spawn_file_actions_init(&a);
	int big = 1 << 28;
	printf("%s", strerrorname_np(posix_spawn_file_actions_adddup2(&a, 1, big)));
	printf(" %s", strerrorname_np(posix_spawn_file_actions_adddup2(&a, big, 1)));
	printf(" %s", strerrorname_np(posix_spawn_file_actions_addopen(&a, big, "/dev/null", 0, 0)));
	printf(" %s\n", strerrorname_np(posix_spawn_file_actions_addclose(&a, -1)));
	posix_spawn_file_actions_destroy(&a);
	return 0;
}
