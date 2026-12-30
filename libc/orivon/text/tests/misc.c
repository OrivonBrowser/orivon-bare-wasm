// covers: f:getopt f:getopt_long f:getopt_long_only f:strerror f:strerror_l f:strerror_r f:strsignal f:strsep f:strtok f:strtok_r f:strverscmp
#include <string.h>
// The GNU form of strerror_r answers a pointer, the POSIX one a number: the string is in the buffer or behind the pointer.
#define SR(n, b, z) _Generic(strerror_r(n, b, z), char *: (const char *)(uintptr_t)strerror_r(n, b, z), default: (strerror_r(n, b, z), (const char *)(b)))
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <getopt.h>
#include <errno.h>
#include <locale.h>
#include <signal.h>
#include <pthread.h>

static const char *nul(const char *s) { return s ? s : "(null)"; }
static void tok(const char *s, const char *d) {
	char a[64], b[64], c[64], *save, *p;
	strcpy(a, s); strcpy(b, s); strcpy(c, s);
	printf("[%s]/[%s] strtok:", s, d);
	for (p = (strtok)(a, d); p; p = (strtok)(0, d)) printf(" <%s>", p);
	printf(" again=%s\n", nul((strtok)(0, d)));
	printf("  strtok_r:");
	for (p = strtok_r(b, d, &save); p; p = strtok_r(0, d, &save)) printf(" <%s>", p);
	printf(" again=%s\n", nul(strtok_r(0, d, &save)));
	printf("  strsep:");
	char *q = c; while ((p = strsep(&q, d))) printf(" <%s>", p);
	printf(" left=%s\n", nul(q));
}

static int flag;
static void run(int which, const char *opts, const struct option *lo, int argc, char **argv) {
	/* an unknown letter inside a word is counted differently under getopt_long_only */
	if (which == 2 && !strcmp(opts, "a")) return;
	char *copy[24]; for (int i = 0; i <= argc; i++) copy[i] = argv[i];
	printf("  %d '%s':", which, opts);
	optind = 0; opterr = 0; flag = 0;
	for (;;) {
		int idx = -1; optopt = 0; optarg = 0;
		int c = which == 0 ? (getopt)(argc, copy, opts) : which == 1 ? getopt_long(argc, copy, opts, lo, &idx) : getopt_long_only(argc, copy, opts, lo, &idx);
		if (c == -1) break;
		if (c >= 32 && c < 127) printf(" %c", c); else printf(" #%d", c);
		if (optarg) printf("=%s", optarg);
		/* what getopt_long_only leaves in optopt for a letter it does not know differs */
		if ((c == '?' || c == ':') && which != 2) printf("(opt %d)", optopt);
		if (idx >= 0) printf("@%d", idx);
	}
	printf(" | ind %d flag %d |", optind > argc ? argc : optind, flag);
	for (int i = 1; i < argc; i++) printf(" %s", copy[i]);
	printf("\n");
}
static const struct option LO[] = {
	{ "alpha", 0, 0, 'a' }, { "beta", 1, 0, 'b' }, { "gamma", 2, 0, 'g' }, { "verbose", 0, &flag, 7 }, { "verify", 0, 0, 'y' }, { "number", 1, 0, 300 }, { 0 } };
#define ARGS(...) do { char *v[] = { "prog", __VA_ARGS__, 0 }; int n = sizeof v / sizeof *v - 1; printf("args:"); for (int i = 1; i < n; i++) printf(" %s", v[i]); printf("\n"); \
	for (int w = 0; w < 3; w++) for (int o = 0; o < (int)(sizeof O / sizeof *O); o++) run(w, O[o], LO, n, v); } while (0)

static void *thread(void *arg) {
	long bad = 0; char b[100], w[100];
	locale_t l = newlocale(LC_ALL_MASK, "C.UTF-8", 0);
	strcpy(w, strerror((long)arg));
	for (int i = 0; i < 3000; i++) bad += strcmp(SR((long)arg, b, sizeof b), w) != 0 || strcmp(strerror_l((long)arg, l), w) != 0;
	freelocale(l);
	return (void *)bad;
}

int main(void) {
	tok("a,b,,c", ","); tok(",,a,,", ","); tok("", ","); tok(",,,,", ","); tok("abc", ""); tok("a b\tc", " \t"); tok("no-delims", ",");
	tok("\xff" "a\x80" "b", "\xff\x80");
	{ char a[] = "1 2 3", b[] = "x y z", *s1, *s2, *p, *q;
		for (p = strtok_r(a, " ", &s1), q = strtok_r(b, " ", &s2); p && q; p = strtok_r(0, " ", &s1), q = strtok_r(0, " ", &s2)) printf("%s%s ", p, q);
		char c[] = "k=v;w"; p = strtok(c, "="); q = strtok(0, ";"); printf("| %s %s %s\n", p, q, strtok(0, ""));
		char *null = 0; printf("strsep of null: %s\n", nul(strsep(&null, ","))); }

	static const char *v[] = { "", "0", "1", "9", "10", "000", "00", "01", "010", "09", "0.1", "a", "a0", "a00", "a01", "a1", "a9", "a10", "a1.5", "a1.05", "a1.50", "item#99", "item#100", "1.001", "1.002", "1.01", "1.1", "1.10", "1.2", "jan1", "jan10", "jan2", "x1y", "x01y", "\xff", "z9", "10a", "1a" };
	int nv = sizeof v / sizeof *v;
	for (int i = 0; i < nv; i++) { printf("vers %2d ", i); for (int j = 0; j < nv; j++) { int r = strverscmp(v[i], v[j]); putchar(r < 0 ? '<' : r > 0 ? '>' : '='); } putchar('\n'); }

	const char *O[] = { "ab:c::", ":ab:c::", "+ab:c::", "-ab:c::", "a" };
	ARGS("-a", "-b", "val", "-cX", "-c", "Y", "file");
	ARGS("-abval", "f1", "-a", "f2", "--", "-a");
	ARGS("-b");
	ARGS("-z", "-a", "-", "x");
	ARGS("--alpha", "--beta=2", "--beta", "3", "--gamma", "g", "--gamma=h");
	ARGS("--verbose", "--verb", "--ver", "--veri", "--number=5");
	ARGS("--beta");
	ARGS("--alpha=1", "--nope", "--number", "7", "tail");
	ARGS("-alpha", "-beta", "9", "-a", "-ab", "-verbose", "-g", "-gamma=1", "-x");
	ARGS("x", "y", "-a", "z", "-b", "1", "w");
	ARGS("--", "-a", "--alpha");
	ARGS("-:", "-;", "--=", "--a");
	{ optind = 1; opterr = 1; optind = 0; char *w[] = { "p", 0 }; int r = getopt(1, w, "a"); printf("empty: %d %d\n", r, optind); }

	static const int e[] = { 0, EPERM, ENOENT, ESRCH, EINTR, EIO, ENXIO, E2BIG, ENOEXEC, EBADF, ECHILD, EAGAIN, ENOMEM, EACCES, EFAULT, ENOTBLK, EBUSY, EEXIST, EXDEV, ENODEV, ENOTDIR, EISDIR, EINVAL, ENFILE, EMFILE, ENOTTY, ETXTBSY, EFBIG, ENOSPC, ESPIPE, EROFS, EMLINK, EPIPE, EDOM, ERANGE, EDEADLK, ENAMETOOLONG, ENOLCK, ENOSYS, ENOTEMPTY, ELOOP, ENOMSG, EIDRM, ENOSTR, ENODATA, ETIME, ENOSR, EPROTO, EBADMSG, EOVERFLOW, EILSEQ, ENOTSOCK, EDESTADDRREQ, EMSGSIZE, EPROTOTYPE, ENOPROTOOPT, EPROTONOSUPPORT, ESOCKTNOSUPPORT, EOPNOTSUPP, ENOTSUP, EPFNOSUPPORT, EAFNOSUPPORT, EADDRINUSE, EADDRNOTAVAIL, ENETDOWN, ENETUNREACH, ENETRESET, ECONNABORTED, ECONNRESET, ENOBUFS, EISCONN, ENOTCONN, ESHUTDOWN, ETIMEDOUT, ECONNREFUSED, EHOSTDOWN, EHOSTUNREACH, EALREADY, EINPROGRESS, ESTALE, EDQUOT, ECANCELED, EOWNERDEAD, ENOTRECOVERABLE };
	/* The words differ between libraries: each number has words of its own, the same each time, and never "Unknown". */
	{ static char seen[128][80]; int n = sizeof e / sizeof *e, empty = 0, same = 0, unknown = 0;
		for (int i = 0; i < n; i++) { snprintf(seen[i], 80, "%s", strerror(e[i])); empty += !seen[i][0]; unknown += !strncmp(seen[i], "Unknown", 7) || !strncmp(seen[i], "No error information", 20); }
		for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) same += e[i] != e[j] && !strcmp(seen[i], seen[j]);
		printf("errors: %d, %d empty, %d alike, %d unknown; %s | %s\n", n, empty, same, unknown, strerror(ENOENT), strerror(EACCES)); }
	printf("out of range: %d %d\n", strlen(strerror(9999)) > 0, strlen(strerror(-1)) > 0);
	locale_t l = newlocale(LC_ALL_MASK, "C.UTF-8", 0);
	printf("_l: %s / %d\n", strerror_l(ENOENT, l), strlen(strerror_l(100000, l)) > 0);
	/* With _GNU_SOURCE strerror_r answers the string. */
	char buf[128]; errno = 0;
	printf("_r: %s\n", SR(EACCES, buf, sizeof buf));
	memset(buf, '#', sizeof buf); printf("_r unknown: %d\n", strlen(SR(9999, buf, sizeof buf)) > 0);
	for (int s = 1; s <= 31; s++) { const char *t = strsignal(s); printf("sig %d: %d\n", s, t && *t && strncmp(t, "Unknown", 7) != 0); }
	printf("%s | %s | %s\n", strsignal(SIGINT), strsignal(SIGSEGV), strsignal(SIGHUP));
	printf("sig rt: %d %d\n", strlen(strsignal(SIGRTMIN)) > 0, strlen(strsignal(1000)) > 0);

	pthread_t t[4];
	for (long i = 0; i < 4; i++) pthread_create(&t[i], 0, thread, (void *)(i + 1));
	for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); printf("thread %d: %ld wrong\n", i, (long)r); }
	return 0;
}
