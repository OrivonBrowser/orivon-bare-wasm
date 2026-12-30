// covers: f:setlocale f:newlocale f:duplocale f:freelocale f:uselocale f:nl_langinfo f:nl_langinfo_l f:localeconv f:strfmon f:strfmon_l f:bind_textdomain_codeset
#include <locale.h>
#include <langinfo.h>
#include <monetary.h>
#include <libintl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <wctype.h>
#include <wchar.h>
#include <errno.h>
#include <pthread.h>

static const char *nul(const char *s) { return s ? s : "(null)"; }
/* The name ASCII goes by differs; %T and %H:%M:%S are the same format. */
static const char *cs(const char *s) { return !strcmp(s, "ANSI_X3.4-1968") || !strcmp(s, "ASCII") ? "ascii" : s; }
static const nl_item items[] = { D_FMT, T_FMT_AMPM, AM_STR, PM_STR, DAY_1, DAY_7, ABDAY_1, ABDAY_7, MON_1, MON_12, ABMON_1, ABMON_12, RADIXCHAR, THOUSEP, YESEXPR, NOEXPR };
static void info(locale_t l) {
	for (int i = 0; i < (int)(sizeof items / sizeof *items); i++) printf("%d=[%s] ", i, l ? nl_langinfo_l(items[i], l) : nl_langinfo(items[i]));
	printf("codeset=%s T=%d DT=%d", cs(l ? nl_langinfo_l(CODESET, l) : nl_langinfo(CODESET)), (int)strlen(nl_langinfo(T_FMT)) > 0, strncmp(nl_langinfo(D_T_FMT), "%a %b %e ", 9) == 0);
	printf("\n");
}
static void conv(void) {
	struct lconv *c = localeconv();
	printf("lconv [%s][%s][%s][%s][%s][%s][%s][%s][%s][%s] %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", c->decimal_point, c->thousands_sep, c->grouping, c->int_curr_symbol, c->currency_symbol, c->mon_decimal_point, c->mon_thousands_sep, c->mon_grouping, c->positive_sign, c->negative_sign,
		c->int_frac_digits, c->frac_digits, c->p_cs_precedes, c->p_sep_by_space, c->n_cs_precedes, c->n_sep_by_space, c->p_sign_posn, c->n_sign_posn, c->int_p_cs_precedes, c->int_p_sep_by_space, c->int_n_cs_precedes, c->int_n_sep_by_space, c->int_p_sign_posn, c->int_n_sign_posn);
}
static void money(const char *f, double a, double b) {
	char s[128]; errno = 0;
	ssize_t r = strfmon(s, sizeof s, f, a, b);
	printf("strfmon %s: %zd [%s]\n", f, r, r < 0 ? (errno == E2BIG ? "E2BIG" : "err") : s);
}
static pthread_barrier_t bar;
static void *thread(void *arg) {
	long n = (long)arg, bad = 0;
	locale_t a = newlocale(LC_ALL_MASK, n & 1 ? "C.UTF-8" : "C", 0), old = uselocale(a);
	bad += old != LC_GLOBAL_LOCALE;
	pthread_barrier_wait(&bar);
	for (int i = 0; i < 2000; i++) {
		bad += (MB_CUR_MAX > 1) != (n & 1);
		bad += strcmp(cs(nl_langinfo(CODESET)), n & 1 ? "UTF-8" : "ascii") != 0;
		bad += uselocale(0) != a;
		locale_t d = duplocale(a); bad += !d; freelocale(d);
	}
	uselocale(LC_GLOBAL_LOCALE); freelocale(a);
	return (void *)bad;
}
int main(void) {
	printf("start: %s | %s\n", setlocale(LC_ALL, 0), setlocale(LC_CTYPE, 0));
	printf("codeset %s mb %d\n", cs(nl_langinfo(CODESET)), (int)MB_CUR_MAX);
	info(0); conv();
	static const char *names[] = { "C", "POSIX", "C.UTF-8" };
	unsetenv("LC_ALL"); unsetenv("LC_CTYPE"); unsetenv("LC_NUMERIC"); unsetenv("LANG");
	for (int i = 0; i < 3; i++) { char *r = setlocale(LC_ALL, names[i]); printf("set '%s': %d %s | codeset %s mb %d\n", names[i], r != 0, setlocale(LC_CTYPE, 0), cs(nl_langinfo(CODESET)), MB_CUR_MAX > 1); }
	setenv("LANG", "C.UTF-8", 1); { int ok = setlocale(LC_ALL, "") != 0; printf("LANG: %d %s %s\n", ok, setlocale(LC_CTYPE, 0), cs(nl_langinfo(CODESET))); }
	setenv("LC_CTYPE", "C", 1); { char *r = setlocale(LC_CTYPE, ""); printf("LC_CTYPE: %s %s\n", nul(r), cs(nl_langinfo(CODESET))); }
	setenv("LC_ALL", "C.UTF-8", 1); { char *r = setlocale(LC_CTYPE, ""); printf("LC_ALL: %s %s\n", nul(r), cs(nl_langinfo(CODESET))); }
	/* A character set that is not UTF-8 is refused, as a locale the machine lacks is. */
	setenv("LC_ALL", "xx_NO.nothing", 1); printf("env nonsense: %s\n", nul(setlocale(LC_ALL, "")));
	unsetenv("LC_ALL"); unsetenv("LC_CTYPE"); unsetenv("LANG");
	setlocale(LC_ALL, "C");
	printf("refused: %s, still %s\n", nul(setlocale(LC_ALL, "nope.ISO-8859-99")), setlocale(LC_ALL, 0));
	printf("bad category: %s %s\n", nul(setlocale(99, "C")), nul(setlocale(-1, 0)));
	{ const char *a = setlocale(LC_COLLATE, 0), *b = setlocale(LC_CTYPE, "C.UTF-8"), *c = setlocale(LC_MONETARY, 0), *d = setlocale(LC_NUMERIC, "C"), *e = setlocale(LC_TIME, "POSIX"), *f = setlocale(LC_MESSAGES, 0); printf("each: %s %s %s %s %s %s\n", a, b, c, d, e, f); }
	{ char *mixed = strdup(setlocale(LC_ALL, 0)); setlocale(LC_ALL, "C"); char *r = setlocale(LC_ALL, mixed); printf("mixed comes back: %d %s\n", r != 0, setlocale(LC_CTYPE, 0)); free(mixed); }
	setlocale(LC_ALL, "C.UTF-8"); info(0); conv();
	{ char s[64]; printf("printf keeps the point: %.2f %'d\n", 1234.5, 1234567); snprintf(s, 64, "%g", 0.5); printf("%s %g\n", s, atof("2.5")); }
	/* locale objects */
	errno = 0; locale_t l = newlocale(LC_ALL_MASK, "nope.ISO-8859-99", 0); printf("new refused: %d %s\n", l == 0, errno == ENOENT ? "ENOENT" : "other");
	locale_t c = newlocale(LC_ALL_MASK, "C", 0), u = newlocale(LC_CTYPE_MASK, "C.UTF-8", 0), p = newlocale(LC_ALL_MASK, "POSIX", 0), e = newlocale(LC_ALL_MASK, "", 0);
	printf("made %d %d %d %d\n", !!c, !!u, !!p, !!e);
	info(c); info(u);
	printf("_l: %d %d %x %x\n", iswalpha_l('e', c) != 0, iswalpha_l(0xe9, u) != 0, (unsigned)towupper_l('e', c), (unsigned)towupper_l(0xe9, u));
	{ locale_t b = newlocale(LC_CTYPE_MASK, "C", u); printf("from a base: %d %s\n", !!b, b ? cs(nl_langinfo_l(CODESET, b)) : ""); u = b; }
	{ locale_t d = duplocale(u), g = duplocale(LC_GLOBAL_LOCALE); printf("dup: %d %d %s %s\n", !!d, !!g, cs(nl_langinfo_l(CODESET, d)), cs(nl_langinfo_l(CODESET, g))); freelocale(d); freelocale(g); }
	{ locale_t old = uselocale(c); printf("use: %d %s %d, ", old == LC_GLOBAL_LOCALE, cs(nl_langinfo(CODESET)), (int)MB_CUR_MAX); printf("query %d, ", uselocale(0) == c);
		wchar_t w; printf("mbrtowc %d, global still %s\n", (int)mbrtowc(&w, "e", 1, 0), setlocale(LC_CTYPE, 0)); uselocale(old); printf("back: %s %d\n", cs(nl_langinfo(CODESET)), uselocale(0) == LC_GLOBAL_LOCALE); }
	{ char *before = malloc(100); for (int i = 0; i < 100000; i++) { locale_t n = duplocale(u); if (!n) { puts("new failed"); break; } freelocale(n); }
		char *after = malloc(100); printf("freed: %d\n", llabs((long long)(after - before)) < 4000000); }
	/* money, in the C locale */
	setlocale(LC_ALL, "C");
	money("%n %i", 1234.567, -1234.567); money("%10n|%-10n|", 3.5, 4.25); money("%#5n %#5n", 123.45, -123.45); money("%.3n %.0i", 2.5555, 7.5); money("%=*#6n %^n", 45.6, 1234567.0);
	money("%!n %(n", 9.99, -9.99); money("%% %n%n", 0, -0.0); money("text only", 0, 0);
	{ char s[8]; errno = 0; ssize_t r = strfmon(s, 3, "%n", 123.0); printf("strfmon no room: %zd %d\n", r, errno == E2BIG); r = strfmon(s, 8, "%n", 123.0); printf("fits: %zd [%s]\n", r, s);
		r = strfmon_l(s, 8, c, "%n", 5.0); printf("strfmon_l: %zd [%s]\n", r, s); }
	/* four threads, each with a locale of its own */
	setlocale(LC_ALL, "C"); pthread_barrier_init(&bar, 0, 4); pthread_t t[4];
	for (long i = 0; i < 4; i++) pthread_create(&t[i], 0, thread, (void *)i);
	for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); printf("thread %d: %ld wrong\n", i, (long)r); }
	/* the codeset of messages: see bind_textdomain_codeset */
	{ const char *a = nul(bind_textdomain_codeset("d", "UTF-8")), *b = nul(bind_textdomain_codeset("d", 0)); printf("codeset bind: %s %s\n", a, b); }
	freelocale(c); freelocale(u); freelocale(p); freelocale(e);
	return 0;
}
