// covers: f:isalnum f:isalnum_l f:isalpha f:isalpha_l f:isascii f:isblank f:isblank_l f:iscntrl f:iscntrl_l f:isdigit f:isdigit_l f:isgraph f:isgraph_l
// covers: f:islower f:islower_l f:isprint f:isprint_l f:ispunct f:ispunct_l f:isspace f:isspace_l f:isupper f:isupper_l f:isxdigit f:isxdigit_l
// covers: f:toascii f:tolower f:tolower_l f:toupper f:toupper_l
// Every byte and EOF, in the C and C.UTF-8 locales, plain and _l, called through pointers so no macro answers.
#include <ctype.h>
#include <locale.h>
#include <stdio.h>
#include <pthread.h>

#define CLASSES(X) X(isalnum) X(isalpha) X(isblank) X(iscntrl) X(isdigit) X(isgraph) X(islower) X(isprint) X(ispunct) X(isspace) X(isupper) X(isxdigit)

static void row(const char *name, int (*f)(int)) {
	printf("%s:", name);
	for (int c = -1, run = -2; c <= 256; c++) {
		int v = c <= 255 && f(c) != 0;
		if (v && run == -2) run = c;
		else if (!v && run != -2) { printf(" %d-%d", run, c - 1); run = -2; }
	}
	printf("\n");
}
static void row_l(const char *name, int (*f)(int, locale_t), locale_t l) {
	printf("%s:", name);
	for (int c = -1, run = -2; c <= 256; c++) {
		int v = c <= 255 && f(c, l) != 0;
		if (v && run == -2) run = c;
		else if (!v && run != -2) { printf(" %d-%d", run, c - 1); run = -2; }
	}
	printf("\n");
}
static void maps(const char *name, int (*f)(int)) {
	printf("%s:", name);
	for (int c = -1; c <= 255; c++) if (f(c) != c) printf(" %d>%d", c, f(c));
	printf("\n");
}
static void maps_l(const char *name, int (*f)(int, locale_t), locale_t l) {
	printf("%s:", name);
	for (int c = -1; c <= 255; c++) if (f(c, l) != c) printf(" %d>%d", c, f(c, l));
	printf("\n");
}
static void all(const char *loc) {
	printf("== %s\n", loc);
	printf("set: %d\n", setlocale(LC_ALL, loc) != 0);
#define P(n) row(#n, (n));
	CLASSES(P)
	maps("tolower", (tolower));
	maps("toupper", (toupper));
	setlocale(LC_ALL, "C");
	locale_t l = newlocale(LC_ALL_MASK, loc, 0);
	printf("newlocale: %d\n", l != 0);
#define Q(n) row_l(#n "_l", (n##_l), l);
	CLASSES(Q)
	maps_l("tolower_l", (tolower_l), l);
	maps_l("toupper_l", (toupper_l), l);
	freelocale(l);
}
static void *thread(void *arg) {
	int n = 0;
	for (int i = 0; i < 10000; i++) n += isalpha('a') != 0 && toupper('q') == 'Q' && !isdigit('x');
	*(int *)arg = n;
	return 0;
}
int main(void) {
	all("C");
	all("C.UTF-8");
	int (*isasc)(int) = isascii, (*toasc)(int) = toascii;
	row("isascii", isasc);
	printf("toascii: %d %d %d %d %d %d\n", toasc(0), toasc(127), toasc(128), toasc(193), toasc(255), toasc(0x1234));
	printf("isascii out: %d %d %d\n", isasc(128) != 0, isasc(-1) != 0, isasc(1000) != 0);
	/* The macro forms a program really writes. */
	int m = 0;
	for (int c = 0; c < 128; c++) m += !!isalpha(c) + !!isdigit(c) * 100 + !!isspace(c) * 10000;
	printf("macros: %d %d %d %d\n", m, _toupper('a'), _tolower('A'), toupper(EOF));
	pthread_t t[4]; int r[4];
	for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, thread, &r[i]);
	for (int i = 0; i < 4; i++) pthread_join(t[i], 0);
	printf("threads: %d %d %d %d\n", r[0], r[1], r[2], r[3]);
	return 0;
}
