// What iconv_open's //IGNORE and //TRANSLIT do with bytes that are no character and characters the target lacks.
#include <errno.h>
#include <iconv.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>
static void run(const char *to, const char *from, const char *in, size_t n, size_t room) {
	iconv_t c = iconv_open(to, from);
	if (c == (iconv_t)-1) { printf("%s refused\n", to); return; }
	char out[256], *i = (char *)in, *o = out; size_t have = n, left = room;
	errno = 0;
	size_t r = iconv(c, &i, &have, &o, &left);
	printf("%s<%s: r=%ld errno=%s left=%zu out=", to, from, (long)r, r == (size_t)-1 ? (errno == EILSEQ ? "EILSEQ" : errno == E2BIG ? "E2BIG" : errno == EINVAL ? "EINVAL" : "?") : "-", have);
	for (char *p = out; p < o; p++) if (*p >= 32 && *p < 127) putchar(*p); else printf("\\x%02x", (unsigned char)*p);
	putchar('\n');
}
int main(void) {
	setlocale(LC_ALL, "C.UTF-8");
	run("UTF-8//IGNORE", "UTF-8", "a\xff" "b", 3, 64);
	run("UTF-8//IGNORE", "UTF-8", "a\xc3", 2, 64);
	run("UTF-8//IGNORE", "UTF-8", "a\xc3\x28z", 4, 64);
	run("ASCII//IGNORE", "UTF-8", "a\xc3\xa9 b", 5, 64);
	run("ASCII//IGNORE", "UTF-8", "a\xc3\xa9 b", 5, 2);
	run("ASCII//TRANSLIT", "UTF-8", "\xc3\xa9\xc3\x80\xc3\x9f\xe2\x80\x9c" "x\xe2\x80\x9d \xe2\x82\xac \xe2\x80\xa6 \xe2\x80\x94 \xc2\xa9 \xc2\xbd \xc3\xa6 \xc3\xb8 \xd0\x96 \xe4\xb8\xad \xc2\xab \xc2\xa0.", 41, 200);
	run("ASCII//TRANSLIT", "UTF-8", "a\xff" "b", 3, 64);
	run("ASCII//TRANSLIT//IGNORE", "UTF-8", "a\xff" "\xc3\xa9", 4, 64);
	run("ASCII//IGNORE//TRANSLIT", "UTF-8", "\xe4\xb8\xad!", 4, 64);
	run("ISO-8859-1//TRANSLIT", "UTF-8", "\xc3\xa9\xe2\x82\xac\xc5\x93", 7, 64);
	run("ISO-8859-1//IGNORE", "UTF-8", "\xc3\xa9\xe2\x82\xacz", 6, 64);
	run("ascii//ignore", "UTF-8", "\xc3\xa9z", 3, 64);
	return 0;
}
