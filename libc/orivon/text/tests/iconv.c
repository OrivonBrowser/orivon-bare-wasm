// covers: f:iconv f:iconv_open f:iconv_close
#include <iconv.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <locale.h>
#include <pthread.h>

static const char *err(void) { return errno == EILSEQ ? "EILSEQ" : errno == EINVAL ? "EINVAL" : errno == E2BIG ? "E2BIG" : errno == EBADF ? "EBADF" : "other"; }
/* One conversion of n bytes into room bytes, and what became of it. */
static void conv(const char *to, const char *from, const void *in, size_t n, size_t room) {
	iconv_t cd = iconv_open(to, from);
	printf("%s>%s %zu/%zu:", from, to, n, room);
	if (cd == (iconv_t)-1) { printf(" open %s\n", err()); return; }
	char src[256], dst[512], *ip = src, *op = dst; size_t il = n, ol = room;
	memcpy(src, in, n); memset(dst, '#', sizeof dst); errno = 0;
	size_t r = iconv(cd, &ip, &il, &op, &ol);
	if (r == (size_t)-1) printf(" %s", err()); else printf(" %zu", r);
	printf(" read %d wrote %d:", (int)(ip - src), (int)(op - dst));
	for (char *p = dst; p < op; p++) printf(" %02x", (unsigned char)*p);
	/* what the state holds at the end */
	char *o2 = op; size_t l2 = dst + sizeof dst - op; r = iconv(cd, 0, 0, &o2, &l2);
	if (r != 0) printf(" reset=%zd", (ssize_t)r);
	if (o2 != op) { printf(" then"); for (char *p = op; p < o2; p++) printf(" %02x", (unsigned char)*p); }
	printf("%s\n", iconv_close(cd) ? " close!" : "");
}
static const char *single[] = { "US-ASCII", "ISO-8859-1", "ISO-8859-2", "ISO-8859-3", "ISO-8859-4", "ISO-8859-5", "ISO-8859-6", "ISO-8859-7", "ISO-8859-8", "ISO-8859-9", "ISO-8859-10", "ISO-8859-11", "ISO-8859-13", "ISO-8859-14", "ISO-8859-15", "ISO-8859-16",
	"WINDOWS-1250", "WINDOWS-1251", "WINDOWS-1252", "WINDOWS-1253", "WINDOWS-1254", "WINDOWS-1255", "WINDOWS-1256", "WINDOWS-1257", "WINDOWS-1258", "KOI8-R", "KOI8-U", "CP437", "CP850", "CP866", "TIS-620" };
static void *thread(void *arg) {
	long bad = 0;
	for (int i = 0; i < 300; i++) {
		iconv_t cd = iconv_open("UTF-16LE", arg); if (cd == (iconv_t)-1) return (void *)-1L;
		char in[] = "abc\xe9", out[16], *ip = in, *op = out; size_t il = 4, ol = 16;
		bad += iconv(cd, &ip, &il, &op, &ol) != 0 || ol != 8 || iconv_close(cd);
	}
	return (void *)bad;
}
int main(void) {
	/* every byte of every single-byte set, and back */
	for (int s = 0; s < (int)(sizeof single / sizeof *single); s++) {
		iconv_t d = iconv_open("UTF-32BE", single[s]), e = iconv_open(single[s], "UTF-32BE");
		printf("%s %d %d:", single[s], d != (iconv_t)-1, e != (iconv_t)-1);
		if (d == (iconv_t)-1 || e == (iconv_t)-1) { puts(""); continue; }
		int wrong = 0;
		for (int b = 0; b < 256; b++) {
			char in = b, out[16], back[16], *ip = &in, *op = out; size_t il = 1, ol = 16;
			iconv(d, 0, 0, 0, 0);
			size_t r = iconv(d, &ip, &il, &op, &ol);
			if (!strcmp(single[s], "WINDOWS-1255") || !strcmp(single[s], "WINDOWS-1258")) { char *o2 = op; iconv(d, 0, 0, &o2, &ol); op = o2; }
			if (b >= 0x80 && b <= 0xa0 && !strcmp(single[s], "TIS-620")) continue; /* C1 controls or nothing: the libraries differ */
			if (r == (size_t)-1) { printf(" %02x!%c", b, errno == EILSEQ ? 'S' : errno == EINVAL ? 'V' : '?'); continue; }
			unsigned u = (unsigned char)out[0] << 24 | (unsigned char)out[1] << 16 | (unsigned char)out[2] << 8 | (unsigned char)out[3];
			if (op - out != 4) { wrong++; continue; }
			if (u != b) printf(" %02x=%x", b, u);
			ip = out; il = 4; op = back; ol = 16; iconv(e, 0, 0, 0, 0);
			r = iconv(e, &ip, &il, &op, &ol);
			if (r != 0 || op - back != 1 || (unsigned char)back[0] != b) wrong++;
		}
		printf(" | %d wrong\n", wrong); iconv_close(d); iconv_close(e);
	}
	/* Unicode forms of the same text */
	const char *t = "A\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";
	static const char *u[] = { "UTF-8", "UTF-16LE", "UTF-16BE", "UTF-16", "UTF-32LE", "UTF-32BE", "UTF-32", "UCS-2LE", "UCS-2BE", "UCS-4LE", "UCS-4BE", "WCHAR_T", "UCS-4", "UCS-2" };
	for (int i = 0; i < 14; i++) {
		conv(u[i], "UTF-8", t, strlen(t), 100);
		iconv_t cd = iconv_open(u[i], "UTF-8"), back = iconv_open("UTF-8", u[i]);
		if (cd == (iconv_t)-1 || back == (iconv_t)-1) { puts("no"); continue; }
		char a[64], b[64], c[64], *ip = strcpy(a, "A\xc3\xa9\xe2\x82\xac"), *op = b; size_t il = 6, ol = 64;
		iconv(cd, &ip, &il, &op, &ol);
		size_t n = op - b; ip = b; il = n; op = c; ol = 64; size_t r = iconv(back, &ip, &il, &op, &ol);
		printf("%s back: %zd %d\n", u[i], (ssize_t)r, op - c == 6 && !memcmp(c, a, 6));
		iconv_close(cd); iconv_close(back);
	}
	/* a byte order mark decides, and is left out */
	conv("UTF-8", "UTF-16", "\xff\xfe" "a\0", 4, 100); conv("UTF-8", "UTF-16", "\xfe\xff" "\0a", 4, 100);
	conv("UTF-8", "UTF-32", "\xff\xfe\0\0" "a\0\0\0", 8, 100); conv("UTF-8", "UTF-32", "\0\0\xfe\xff" "\0\0\0a", 8, 100);
	conv("UTF-8", "UTF-16LE", "\xff\xfe" "a\0", 4, 100); conv("UTF-8", "UTF-8", "\xef\xbb\xbf" "a", 4, 100);
	/* broken input */
	static const struct { const char *s; int n; } bad[] = { {"ab\xff" "c",4}, {"ab\xc3",3}, {"a\xe2\x82",3}, {"a\xf0\x9f\x98",4}, {"\x80",1}, {"\xc0\x80",2}, {"\xe0\x80\x80",3}, {"\xed\xa0\x80",3}, {"\xf4\x90\x80\x80",4}, {"\xc3\x28",2}, {"a\0b",3} };
	for (int i = 0; i < 11; i++) conv("UTF-16LE", "UTF-8", bad[i].s, bad[i].n, 100);
	conv("UTF-8", "UTF-16LE", "a\0b", 3, 100); conv("UTF-8", "UTF-16LE", "\x3d\xd8", 2, 100); conv("UTF-8", "UTF-16LE", "\x3d\xd8" "a\0", 4, 100); conv("UTF-8", "UTF-16LE", "\x00\xde" "a\0", 4, 100);
	conv("UTF-8", "UTF-32LE", "a\0\0", 3, 100); conv("UTF-8", "UTF-32LE", "\0\0\x11\0", 4, 100); conv("UTF-8", "UTF-32LE", "\0\xd8\0\0", 4, 100);
	conv("UTF-8", "US-ASCII", "a\x80", 2, 100); conv("US-ASCII", "UTF-8", "a\xc3\xa9z", 4, 100); conv("ISO-8859-1", "UTF-8", "a\xe2\x82\xac", 4, 100);
	/* no room */
	for (int room = 0; room <= 8; room++) conv("UTF-8", "UTF-32LE", "a\0\0\0\xac\x20\0\0b\0\0\0", 12, room);
	conv("UTF-16LE", "UTF-8", "\xf0\x9f\x98\x80", 4, 3); conv("UTF-16", "UTF-8", "ab", 2, 3); conv("UTF-32", "UTF-8", "ab", 2, 6);
	/* names */
	static const char *names[] = { "utf-8", "UTF8", "Utf-8", "latin1", "LATIN1", "ascii", "ANSI_X3.4-1968", "ISO8859-15", "iso_8859-1", "cp1252", "CP1251", "koi8r", "eucjp", "EUC-JP", "SHIFT_JIS", "sjis", "cp936", "GB2312", "GBK", "CP936", "GB18030", "BIG5", "BIG5-HKSCS", "CP950", "EUC-KR", "CP949", "ISO-2022-JP", "", "nope" };
	for (int i = 0; i < 29; i++) { iconv_t cd = iconv_open("UTF-8", names[i]); printf("name '%s': %d %s\n", names[i], cd != (iconv_t)-1, cd == (iconv_t)-1 ? err() : "-"); if (cd != (iconv_t)-1) iconv_close(cd); }
	/* "" and char are the locale's set */
	setlocale(LC_ALL, "C.UTF-8"); conv("", "ISO-8859-1", "\xe9", 1, 10); conv("WCHAR_T", "", "\xc3\xa9", 2, 10); setlocale(LC_ALL, "C");
	/* //IGNORE and //TRANSLIT */
	conv("US-ASCII//IGNORE", "UTF-8", "a\xc3\xa9z", 4, 100); conv("US-ASCII//TRANSLIT", "UTF-8", "a\xe2\x80\x94z", 5, 100); conv("UTF-8//IGNORE", "UTF-8", "a\xffz", 3, 100);
	conv("US-ASCII//IGNORE", "UTF-8", "\xc3\xa9\xc3\xa9", 4, 100); conv("US-ASCII//TRANSLIT//IGNORE", "UTF-8", "a\xe2\x80\xa6z", 5, 100);
	conv("UCS-2LE", "UTF-8", "a\xf0\x9f\x98\x80z", 6, 100); conv("UCS-2LE//IGNORE", "UTF-8", "a\xf0\x9f\x98\x80z", 6, 100);
	/* 1 MB through a small buffer */
	{ iconv_t cd = iconv_open("UTF-16LE", "UTF-8"); size_t n = 1 << 20; char *in = malloc(n), out[1021], *ip = in; size_t il = n, total = 0; unsigned h = 0; int calls = 0;
		for (size_t i = 0; i + 4 <= n; i += 4) memcpy(in + i, "a\xe2\x82\xac", 4);
		while (il) { char *op = out; size_t ol = sizeof out; size_t r = iconv(cd, &ip, &il, &op, &ol); calls++; for (char *p = out; p < op; p++) h = h * 31 + (unsigned char)*p; total += op - out; if (r == (size_t)-1 && errno != E2BIG) break; }
		printf("big: %zu left %zu hash %08x\n", total, il, h); free(in); iconv_close(cd); }
	pthread_t th[4]; static const char *tc[] = { "ISO-8859-1", "WINDOWS-1252", "ISO-8859-15", "CP850" };
	for (int i = 0; i < 4; i++) pthread_create(&th[i], 0, thread, (void *)tc[i]);
	for (int i = 0; i < 4; i++) { void *r; pthread_join(th[i], &r); printf("thread %d: %ld wrong\n", i, (long)r); }
	for (int i = 0; i < 2000; i++) { iconv_t cd = iconv_open("UTF-8", "SHIFT_JIS"); if (cd == (iconv_t)-1 || iconv_close(cd)) { puts("open failed"); break; } }
	puts("end");
	return 0;
}
