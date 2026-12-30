// covers: f:iconv f:mbrtowc f:wcwidth f:getopt f:regexec f:fgetws f:strtok_r f:setlocale
// build: fork
// What text tools do, in small: count wide characters as wc does, convert a stream as iconv(1) does with characters cut at every read,
// pick options and match lines as grep does, and keep a locale across fork.
#include <ctype.h>
#include <errno.h>
#include <iconv.h>
#include <locale.h>
#include <regex.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>

static const char text[] = "caf\xc3\xa9 \xe4\xb8\x80\xe4\xba\x8c\tx\n\xf0\x9f\x98\x80 na\xc3\xafve  words here\n";
static volatile sig_atomic_t ticks;
static void tick(int s) { ticks++; }

/* The text arrives in pieces of `size` bytes through a pipe. */
static int feed(int size) {
	int fd[2];
	if (pipe(fd)) return -1;
	if (!fork()) {
		close(fd[0]);
		for (int r = 0; r < 200; r++)
			for (size_t at = 0; at < sizeof text - 1; at += size) {
				size_t n = sizeof text - 1 - at < (size_t)size ? sizeof text - 1 - at : (size_t)size;
				if (write(fd[1], text + at, n) != (ssize_t)n) _exit(1);
			}
		_exit(0);
	}
	close(fd[1]);
	return fd[0];
}
static void count(int size) {
	int fd = feed(size), words = 0, lines = 0, in = 0, col = 0, widest = 0, status = -1;
	long chars = 0, bytes = 0, n;
	char buf[7];
	mbstate_t st = {0};
	while ((n = read(fd, buf, sizeof buf)) > 0 || (n < 0 && errno == EINTR)) {
		for (char *p = buf; n > 0;) {
			wchar_t c;
			size_t r = mbrtowc(&c, p, n, &st);
			if (r == (size_t)-2) { bytes += n; break; }
			if (r == (size_t)-1) { printf("bad at %ld\n", bytes); exit(1); }
			p += r; n -= r; bytes += r; chars++;
			if (c == '\n') { lines++; if (col > widest) widest = col; col = 0; }
			else if (c == '\t') col = (col / 8 + 1) * 8;
			else col += wcwidth(c) > 0 ? wcwidth(c) : 0;
			if (iswspace(c)) in = 0; else if (!in) in = 1, words++;
		}
	}
	close(fd); wait(&status);
	printf("pieces of %d: %d lines %d words %ld chars %ld bytes widest %d child %d\n", size, lines, words, chars, bytes, widest, status);
}
static void convert(int size, int room) {
	int fd = feed(size), status = -1;
	iconv_t cd = iconv_open("UTF-32LE", "UTF-8");
	char in[64], out[64];
	size_t have = 0; unsigned hash = 0; long total = 0, n, errs = 0;
	while ((n = read(fd, in + have, 9)) != 0) {
		if (n < 0) continue;
		have += n;
		char *ip = in;
		for (;;) {
			char *op = out; size_t ol = room;
			size_t r = iconv(cd, &ip, &have, &op, &ol);
			for (char *q = out; q < op; q++) hash = hash * 31 + (unsigned char)*q;
			total += op - out;
			if (r != (size_t)-1) break;
			if (errno == E2BIG) continue;
			if (errno != EINVAL) errs++;
			break;
		}
		memmove(in, ip, have);
	}
	iconv_close(cd); close(fd); wait(&status);
	printf("pieces of %d, room %d: %ld bytes out %08x, %zu left, %ld errors\n", size, room, total, hash, have, errs);
}
static void grep(int argc, char **argv) {
	int c, flags = REG_EXTENDED, numbers = 0, only = 0, invert = 0;
	optind = 0;
	while ((c = getopt(argc, argv, "inov")) != -1)
		switch (c) { case 'i': flags |= REG_ICASE; break; case 'n': numbers = 1; break; case 'o': only = 1; break; case 'v': invert = 1; break; default: printf("usage\n"); return; }
	if (argc - optind != 2) { printf("usage %d\n", argc - optind); return; }
	regex_t re;
	if (regcomp(&re, argv[optind], flags)) return;
	char *copy = strdup(argv[optind + 1]), *save;
	int line = 0;
	for (char *l = strtok_r(copy, "\n", &save); l; l = strtok_r(0, "\n", &save)) {
		regmatch_t m; int at = 0, found = 0; line++;
		while (!regexec(&re, l + at, 1, &m, at ? REG_NOTBOL : 0)) {
			found = 1;
			if (!only || invert) break;
			printf("[%.*s]", (int)(m.rm_eo - m.rm_so), l + at + m.rm_so);
			at += m.rm_eo > m.rm_so ? m.rm_eo : m.rm_eo + 1;
			if (at > (int)strlen(l)) break;
		}
		if (found != invert) { if (numbers) printf(" %d:", line); if (!only || invert) printf("%s", l); printf("\n"); }
	}
	free(copy); regfree(&re);
}
int main(void) {
	setvbuf(stdout, 0, _IOLBF, 0);
	printf("locale: %d\n", setlocale(LC_ALL, "C.UTF-8") != 0);
	struct sigaction sa = { .sa_handler = tick, .sa_flags = SA_RESTART };
	sigaction(SIGCHLD, &sa, 0);
	for (int s = 1; s <= 11; s += 2) count(s);
	for (int s = 1; s <= 7; s += 3) for (int room = 4; room <= 20; room += 8) convert(s, room);
	const char *input = "Alpha beta\ngamma ALPHA\n\nna\xc3\xafve line\nlast";
	/* options after the operands, as people type them */
	char *a1[] = { "grep", "al.ha", (char *)input, "-i", "-n", 0 }; grep(5, a1);
	char *a2[] = { "grep", "-o", "[[:alpha:]]+", (char *)input, 0 }; grep(4, a2);
	char *a3[] = { "grep", "a", "-v", (char *)input, 0 }; grep(4, a3);
	pid_t pid = fork();
	if (!pid) {
		wchar_t w[64]; FILE *f = fopen("text", "w"); fputs(text, f); fclose(f); f = fopen("text", "r");
		printf("child: %s %d", setlocale(LC_CTYPE, 0), (int)mbrtowc(w, "\xc3\xa9", 2, 0));
		while (fgetws(w, 64, f)) printf(" %zu", wcslen(w));
		unlink("text");
		printf("\n"); _exit(0);
	}
	int st; waitpid(pid, &st, 0);
	printf("done %d\n", st);
	return 0;
}
