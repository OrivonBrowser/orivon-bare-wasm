// glibc's small calls that musl has none of: signals of BSD and System V, on_exit, groups, conversions, wide text.
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <search.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/timex.h>
#include <sys/uio.h>
#include <time.h>
#include <uchar.h>
#include <unistd.h>
#include <utmp.h>
#include <wchar.h>
#include "orivon_any.h"

extern int __orivon_exit_status;

int sigblock(int mask)
{
	sigset_t set, old;
	memset(&set, 0, sizeof set);
	memset(&old, 0, sizeof old);
	set.__bits[0] = (unsigned)mask;
	return sigprocmask(SIG_BLOCK, &set, &old) ? -1 : (int)old.__bits[0];
}

int sigsetmask(int mask)
{
	sigset_t set, old;
	memset(&set, 0, sizeof set);
	memset(&old, 0, sizeof old);
	set.__bits[0] = (unsigned)mask;
	return sigprocmask(SIG_SETMASK, &set, &old) ? -1 : (int)old.__bits[0];
}

int siggetmask(void)
{
	return sigblock(0);
}

// System V's: the handler is gone once it has run, and the signal is not held back while it runs.
void (*sysv_signal(int sig, void (*handler)(int)))(int)
{
	struct sigaction new = { .sa_handler = handler, .sa_flags = SA_RESETHAND | SA_NODEFER | SA_INTERRUPT }, old;
	if (handler == SIG_ERR) {
		errno = EINVAL;
		return SIG_ERR;
	}
	return sigaction(sig, &new, &old) ? SIG_ERR : old.sa_handler;
}

void (*ssignal(int sig, void (*handler)(int)))(int)
{
	return signal(sig, handler);
}

int gsignal(int sig)
{
	return raise(sig);
}

struct leaving { void (*function)(int, void *); void *argument; };

static void leave(void *p)
{
	struct leaving l = *(struct leaving *)p;
	free(p);
	ORIVON_CALL("vip", l.function, ((long long[]){ __orivon_exit_status, ORIVON_WORD(l.argument) }), __orivon_exit_status, l.argument);
}

int __cxa_atexit(void (*)(void *), void *, void *);

int on_exit(void (*function)(int, void *), void *argument)
{
	struct leaving *l = malloc(sizeof *l);
	if (!l) return -1;
	*l = (struct leaving){ function, argument };
	if (!__cxa_atexit(leave, l, 0)) return 0;
	free(l);
	return -1;
}

int group_member(gid_t gid)
{
	int n = getgroups(0, 0);
	if (n <= 0) return 0;
	gid_t groups[n];
	n = getgroups(n, groups);
	while (n-- > 0) if (groups[n] == gid) return 1;
	return 0;
}

// The file by its place among the descriptors, as fexecve() runs one.
int execveat(int fd, const char *path, char *const argv[], char *const envp[], int flags)
{
	if (flags & ~(AT_EMPTY_PATH | AT_SYMLINK_NOFOLLOW)) {
		errno = EINVAL;
		return -1;
	}
	if (!*path) {
		if (flags & AT_EMPTY_PATH) return fexecve(fd, argv, envp);
		errno = ENOENT;
		return -1;
	}
	if (flags & AT_SYMLINK_NOFOLLOW) {
		struct stat st;
		if (fstatat(fd, path, &st, AT_SYMLINK_NOFOLLOW)) return -1;
		if (S_ISLNK(st.st_mode)) {
			errno = ELOOP;
			return -1;
		}
	}
	if (*path == '/' || fd == AT_FDCWD) return execve(path, argv, envp);
	char whole[PATH_MAX], link[32];
	snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
	ssize_t n = readlink(link, whole, sizeof whole - 1);
	if (n < 0) {
		errno = EBADF;
		return -1;
	}
	struct stat st;
	if (fstat(fd, &st)) return -1;
	if (!S_ISDIR(st.st_mode)) {
		errno = ENOTDIR;
		return -1;
	}
	if ((size_t)n + strlen(path) + 2 > sizeof whole) {
		errno = ENAMETOOLONG;
		return -1;
	}
	whole[n] = '/';
	strcpy(whole + n + 1, path);
	return execve(whole, argv, envp);
}

char *getwd(char *buffer)
{
	if (buffer) return getcwd(buffer, PATH_MAX);
	errno = EINVAL;
	return 0;
}

int getpt(void)
{
	return posix_openpt(O_RDWR);
}

int pthread_yield(void)
{
	return sched_yield();
}

int pthread_mutex_consistent_np(pthread_mutex_t *mutex)
{
	return pthread_mutex_consistent(mutex);
}

int pthread_mutexattr_getrobust_np(const pthread_mutexattr_t *attributes, int *robust)
{
	return pthread_mutexattr_getrobust(attributes, robust);
}

int pthread_mutexattr_setrobust_np(pthread_mutexattr_t *attributes, int robust)
{
	return pthread_mutexattr_setrobust(attributes, robust);
}

int getcpu(unsigned *cpu, unsigned *node)
{
	int here = sched_getcpu();
	if (here < 0) return -1;
	if (cpu) *cpu = here;
	if (node) *node = 0;
	return 0;
}

time_t timelocal(struct tm *tm)
{
	return mktime(tm);
}

int dysize(int year)
{
	return (year % 4 == 0 && year % 100) || year % 400 == 0 ? 366 : 365;
}

int timespec_getres(struct timespec *resolution, int base)
{
	return base == TIME_UTC && (!resolution || !clock_getres(CLOCK_REALTIME, resolution)) ? base : 0;
}

long long strtoq(const char *restrict text, char **restrict end, int base) { return strtoll(text, end, base); }
unsigned long long strtouq(const char *restrict text, char **restrict end, int base) { return strtoull(text, end, base); }
long long wcstoq(const wchar_t *restrict text, wchar_t **restrict end, int base) { return wcstoll(text, end, base); }
unsigned long long wcstouq(const wchar_t *restrict text, wchar_t **restrict end, int base) { return wcstoull(text, end, base); }

static int digits(const char *made, int decimal, int negative, int *point, int *sign, char *buffer, size_t size)
{
	size_t length = strlen(made);
	if (length + 1 > size) {
		errno = ERANGE;
		return -1;
	}
	memcpy(buffer, made, length + 1);
	*point = decimal;
	*sign = negative;
	return 0;
}

static pthread_mutex_t converting = PTHREAD_MUTEX_INITIALIZER;

int ecvt_r(double value, int count, int *restrict point, int *restrict sign, char *restrict buffer, size_t size)
{
	int decimal, negative;
	pthread_mutex_lock(&converting);
	int answer = digits(ecvt(value, count, &decimal, &negative), decimal, negative, point, sign, buffer, size);
	pthread_mutex_unlock(&converting);
	return answer;
}

int fcvt_r(double value, int count, int *restrict point, int *restrict sign, char *restrict buffer, size_t size)
{
	int decimal, negative;
	pthread_mutex_lock(&converting);
	int answer = digits(fcvt(value, count, &decimal, &negative), decimal, negative, point, sign, buffer, size);
	pthread_mutex_unlock(&converting);
	return answer;
}

// C23's: one %, a precision, and one of aAeEfFgG; anything else is not allowed to a program.
static int from(char *buffer, size_t size, const char *format, int wide, double value, long double wider)
{
	char whole[64];
	size_t n = strlen(format);
	if (n < 2 || n + 2 > sizeof whole || *format != '%' || !strchr("aAeEfFgG", format[n - 1])) abort();
	for (size_t i = 1; i + 1 < n; i++)
		if (i == 1 ? format[i] != '.' : format[i] < '0' || format[i] > '9') abort();
	memcpy(whole, format, n - 1);
	if (wide) whole[n - 1] = 'L';
	whole[n - 1 + wide] = format[n - 1];
	whole[n + wide] = 0;
	return wide ? snprintf(buffer, size, whole, wider) : snprintf(buffer, size, whole, value);
}

int strfromd(char *restrict buffer, size_t size, const char *restrict format, double value) { return from(buffer, size, format, 0, value, 0); }
int strfromf(char *restrict buffer, size_t size, const char *restrict format, float value) { return from(buffer, size, format, 0, value, 0); }
int strfroml(char *restrict buffer, size_t size, const char *restrict format, long double value) { return from(buffer, size, format, 1, 0, value); }

wchar_t *wcschrnul(const wchar_t *text, wchar_t c)
{
	while (*text && *text != c) text++;
	return (wchar_t *)text;
}

wchar_t *wmempcpy(wchar_t *restrict to, const wchar_t *restrict text, size_t count)
{
	return wmemcpy(to, text, count) + count;
}

size_t wcslcpy(wchar_t *restrict to, const wchar_t *restrict text, size_t size)
{
	size_t length = wcslen(text);
	if (size) {
		size_t n = length < size ? length : size - 1;
		wmemcpy(to, text, n);
		to[n] = 0;
	}
	return length;
}

size_t wcslcat(wchar_t *restrict to, const wchar_t *restrict text, size_t size)
{
	size_t n = wcsnlen(to, size);
	return n + (n == size ? wcslen(text) : wcslcpy(to + n, text, size - n));
}

// A character's bytes are given one a call: the state holds how many are left and which.
size_t mbrtoc8(char8_t *restrict to, const char *restrict text, size_t n, mbstate_t *restrict state)
{
	static mbstate_t own;
	if (!state) state = &own;
	unsigned *left = (unsigned *)state + 1;
	if (!text) return mbrtoc8(0, "", 1, state);
	if (*left) {
		if (to) *to = *left & 255;
		*left >>= 8;
		return -3;
	}
	wchar_t c;
	size_t taken = mbrtowc(&c, text, n, (mbstate_t *)state);
	if ((ssize_t)taken < 0) return taken;
	unsigned char bytes[4] = { 0 };
	wcrtomb((char *)bytes, c, 0);
	if (to) *to = bytes[0];
	if (c >= 0x80) *left = bytes[1] | bytes[2] << 8 | (unsigned)bytes[3] << 16;
	return taken;
}

// The bytes are kept until they are a character, which is then written whole.
size_t c8rtomb(char *restrict to, char8_t byte, mbstate_t *restrict state)
{
	static mbstate_t own;
	if (!state) state = &own;
	unsigned *kept = (unsigned *)state;
	if (!to) {
		*kept = 0;
		return 1;
	}
	unsigned held = kept[0] >> 24, word = kept[0] & 0xffffff;
	unsigned char bytes[4] = { word, word >> 8, word >> 16, 0 };
	bytes[held++] = byte;
	int need = bytes[0] < 0x80 ? 1 : bytes[0] < 0xe0 ? 2 : bytes[0] < 0xf0 ? 3 : 4;
	int wrong = held == 1 ? (byte >= 0x80 && byte < 0xc2) || byte > 0xf4 : (byte & 0xc0) != 0x80;
	if (held == 2) wrong |= (bytes[0] == 0xe0 && byte < 0xa0) || (bytes[0] == 0xed && byte > 0x9f)
		|| (bytes[0] == 0xf0 && byte < 0x90) || (bytes[0] == 0xf4 && byte > 0x8f);
	if (wrong) {
		errno = EILSEQ;
		return -1;
	}
	if (held < need) {
		kept[0] = held << 24 | bytes[0] | bytes[1] << 8 | bytes[2] << 16;
		return 0;
	}
	kept[0] = 0;
	memcpy(to, bytes, need);
	return need;
}

struct node { const void *key; void *next[2]; int height; };

static void walk(const struct node *n, void (*action)(const void *, VISIT, void *), void *closure)
{
	if (!n) return;
	int only = !n->next[0] && !n->next[1];
	for (int i = 0; i < (only ? 1 : 3); i++) {
		VISIT which = only ? leaf : i == 0 ? preorder : i == 1 ? postorder : endorder;
		if (i) walk(n->next[i - 1], action, closure);
		ORIVON_CALL("vpip", action, ((long long[]){ ORIVON_WORD(n), which, ORIVON_WORD(closure) }), n, which, closure);
	}
}

void twalk_r(const void *root, void (*action)(const void *, VISIT, void *), void *closure)
{
	walk(root, action, closure);
}

int isfdtype(int fd, int type)
{
	struct stat st;
	return fstat(fd, &st) ? -1 : (st.st_mode & S_IFMT) == (mode_t)type;
}

// As where there is no /etc/netgroup: every one is empty.
int setnetgrent(const char *name) { return 0; }
void endnetgrent(void) { }
int getnetgrent(char **restrict host, char **restrict user, char **restrict domain) { return 0; }
int getnetgrent_r(char **restrict host, char **restrict user, char **restrict domain, char *restrict buffer, size_t size) { return 0; }

ssize_t getdirentries(int fd, char *restrict buffer, size_t size, off_t *restrict place)
{
	off_t before = lseek(fd, 0, SEEK_CUR);
	if (before < 0) return -1;
	ssize_t n = getdents(fd, (struct dirent *)buffer, size);
	if (n >= 0 && place) *place = before;
	return n;
}

#undef gnu_dev_major
unsigned gnu_dev_major(unsigned long long device) { return major(device); }
unsigned gnu_dev_minor(unsigned long long device) { return minor(device); }
unsigned long long gnu_dev_makedev(unsigned major, unsigned minor) { return makedev((unsigned long long)major, (unsigned long long)minor); }

int ntp_adjtime(struct timex *t) { return adjtimex(t); }

int ntp_gettimex(struct ntptimeval *to)
{
	struct timex t = { 0 };
	int state = adjtimex(&t);
	*to = (struct ntptimeval){ t.time, t.maxerror, t.esterror, t.tai, { 0 } };
	return state;
}

// No processor here has keys for its pages: what Linux answers on one without.
int pkey_alloc(unsigned flags, unsigned rights)
{
	errno = flags || rights & ~(PKEY_DISABLE_ACCESS | PKEY_DISABLE_WRITE) ? EINVAL : ENOSPC;
	return -1;
}

int pkey_free(int key)
{
	errno = EINVAL;
	return -1;
}

int pkey_get(int key)
{
	errno = ENOSYS;
	return -1;
}

int pkey_set(int key, unsigned rights)
{
	errno = ENOSYS;
	return -1;
}

int pkey_mprotect(void *address, size_t length, int protection, int key)
{
	if (key == -1) return mprotect(address, length, protection);
	errno = EINVAL;
	return -1;
}

static int record(const struct utmp *found, struct utmp *entry, struct utmp **result)
{
	*result = 0;
	if (!found) return -1;
	*entry = *found;
	*result = entry;
	return 0;
}

int getutent_r(struct utmp *entry, struct utmp **result) { return record(getutent(), entry, result); }
int getutid_r(const struct utmp *want, struct utmp *entry, struct utmp **result) { return record(getutid(want), entry, result); }
int getutline_r(const struct utmp *want, struct utmp *entry, struct utmp **result) { return record(getutline(want), entry, result); }

int logout(const char *line)
{
	struct utmp key = { .ut_type = USER_PROCESS }, *found;
	strncpy(key.ut_line, line, sizeof key.ut_line);
	setutent();
	int done = 0;
	if ((found = getutline(&key))) {
		key = *found;
		memset(key.ut_user, 0, sizeof key.ut_user);
		memset(key.ut_host, 0, sizeof key.ut_host);
		gettimeofday(&key.ut_tv, 0);
		key.ut_type = DEAD_PROCESS;
		done = !!pututline(&key);
	}
	endutent();
	return done;
}

void logwtmp(const char *line, const char *name, const char *host)
{
	struct utmp entry = { .ut_pid = getpid(), .ut_type = *name ? USER_PROCESS : DEAD_PROCESS };
	strncpy(entry.ut_line, line, sizeof entry.ut_line);
	strncpy(entry.ut_user, name, sizeof entry.ut_user);
	strncpy(entry.ut_host, host, sizeof entry.ut_host);
	gettimeofday(&entry.ut_tv, 0);
	updwtmp(_PATH_WTMP, &entry);
}
