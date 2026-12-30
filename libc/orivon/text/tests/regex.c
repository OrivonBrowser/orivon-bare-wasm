// covers: f:regcomp f:regerror f:regexec f:regfree
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <pthread.h>

static const char *code(int e) {
	static const struct { int e; const char *n; } t[] = {
		{0,"0"},{REG_NOMATCH,"NOMATCH"},{REG_BADPAT,"BADPAT"},{REG_ECOLLATE,"ECOLLATE"},{REG_ECTYPE,"ECTYPE"},{REG_EESCAPE,"EESCAPE"},{REG_ESUBREG,"ESUBREG"},
		{REG_EBRACK,"EBRACK"},{REG_EPAREN,"EPAREN"},{REG_EBRACE,"EBRACE"},{REG_BADBR,"BADBR"},{REG_ERANGE,"ERANGE"},{REG_ESPACE,"ESPACE"},{REG_BADRPT,"BADRPT"}};
	for (int i = 0; i < (int)(sizeof t / sizeof *t); i++) if (t[i].e == e) return t[i].n;
	return "other";
}
static void one(const char *pat, int cflags, const char *s, int eflags) {
	regex_t re; regmatch_t m[10];
	printf("/%s/%s%s%s%s <%s>%s%s:", pat, cflags & REG_EXTENDED ? "E" : "", cflags & REG_ICASE ? "i" : "", cflags & REG_NEWLINE ? "n" : "", cflags & REG_NOSUB ? "q" : "", s,
		eflags & REG_NOTBOL ? " notbol" : "", eflags & REG_NOTEOL ? " noteol" : "");
	int e = regcomp(&re, pat, cflags);
	if (e) { printf(" comp %s\n", e == REG_BADBR || e == REG_EBRACE ? "brace" : e == REG_BADPAT || e == REG_EBRACK ? "bracket" : code(e)); return; }
	for (int i = 0; i < 10; i++) m[i].rm_so = m[i].rm_eo = -7;
	if (eflags & REG_STARTEND) { m[0].rm_so = 2; m[0].rm_eo = strlen(s) > 4 ? strlen(s) - 2 : strlen(s); }
	e = regexec(&re, s, 10, m, eflags);
	printf(" %s", code(e));
	if (!e) { printf(" sub=%zu", re.re_nsub); for (int i = 0; i < 10; i++) if (cflags & REG_NOSUB ? i == 0 : i <= re.re_nsub || m[i].rm_so != -1) printf(" (%d,%d)", (int)m[i].rm_so, (int)m[i].rm_eo); }
	printf("\n");
	regfree(&re);
}
#define E REG_EXTENDED
static void *thread(void *arg) {
	regex_t *re = arg; long bad = 0; regmatch_t m[3];
	for (int i = 0; i < 500; i++) bad += regexec(re, "key = value", 3, m, 0) || m[1].rm_eo != 3 || m[2].rm_so != 6;
	return (void *)bad;
}
int main(void) {
	/* basic */
	one("abc", 0, "xxabcx", 0); one("a.c", 0, "a\nc", 0); one("a*", 0, "bbb", 0); one("^*a", 0, "*a", 0); one("*a", 0, "x*a", 0); one("a+b?", 0, "aa+b?", 0);
	one("a\\+b", 0, "xaaab", 0); one("a\\?b", 0, "b", 0); one("a\\|b", 0, "xxb", 0); one("\\(ab\\)*c", 0, "ababc", 0); one("a\\{2,3\\}", 0, "aaaaa", 0);
	one("a{2}", 0, "a{2}", 0); one("(a|b)", 0, "(a|b)", 0); one("\\(a*\\)b\\1", 0, "aabaa", 0); one("\\(.\\)\\(.\\)\\2\\1", 0, "xxabbayy", 0); one("a^b$c", 0, "a^b$c", 0);
	one("\\(^a\\)", 0, "a", 0); one("\\(a$\\)", 0, "ba", 0); one("\\(a\\)\\2", 0, "a", 0); one("a\\{3,1\\}", 0, "a", 0); one("\\(", 0, "", 0); one("\\)", 0, "", 0); one("a\\{1", 0, "", 0); one("[a", 0, "", 0); one("a\\", 0, "", 0);
	/* extended */
	one("a|ab", E, "xabc", 0); one("(a|ab)(c|bcd)(d*)", E, "abcd", 0); one("(a*)*b", E, "aab", 0); one("(a*)+", E, "b", 0); one("(a)|(b)", E, "b", 0);
	one("x(y)?z", E, "xz", 0); one("(ab|a)(b*)", E, "abbb", 0); one("a{0}b", E, "aab", 0); one("a{2,}", E, "caaaa", 0); one("a{,2}", E, "aaa", 0); one("a{255}", E, "a", 0);  one("a{2,1}", E, "a", 0);
	one("{1}", E, "a", 0); one("a|*b", E, "b", 0); one("*", E, "*", 0); one("a**", E, "aaa", 0); one("a+?", E, "aaa", 0); one("()", E, "x", 0); one("(|a)", E, "a", 0); one("a||b", E, "b", 0);
	one("(", E, "", 0); one(")", E, ")", 0); one("a)", E, "a)", 0); one("[z-a]", E, "", 0); one("[[:foo:]]", E, "", 0); one("[[.ab.]]", E, "", 0); one("[", E, "", 0); one("[]", E, "", 0); one("\\", E, "", 0); one("a{", E, "a{", 0); one("a{x}", E, "a{x}", 0);
	one("(a)\\1", E, "aa", 0); one("^(a+)\\1$", E, "aaaaaa", 0); one("(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)\\9", E, "abcdefghiji", 0);
	/* brackets and classes */
	const char *cls[] = { "alnum", "alpha", "blank", "cntrl", "digit", "graph", "lower", "print", "punct", "space", "upper", "xdigit" };
	for (int i = 0; i < 12; i++) { char p[64], np[64]; sprintf(p, "[[:%s:]]+", cls[i]); sprintf(np, "[^[:%s:]]+", cls[i]); one(p, E, "  aZ9_\t!f\001g ", 0); one(np, E, "  aZ9_\t!f\001g ", 0); }
	one("[]a]+", E, "x]a]", 0); one("[^]a]+", E, "]axy]", 0); one("[a-]+", E, "b-a-", 0); one("[-a]+", E, "b-a", 0); one("[\\]", E, "a\\b", 0); one("[[]+", E, "a[[", 0);
	one("[[.-.]a]+", E, "x-a-", 0); one("[[=a=]]+", E, "baab", 0); 
	one("\\w+", E, " ab_1 ", 0); one("\\W+", E, "ab !?cd", 0); one("\\s+", E, "a \t\nb", 0); one("\\S+", E, "  ab  ", 0);
	one("\\bfoo\\b", E, "afoo foo", 0); one("\\Bfoo", E, "foo afoo", 0); one("\\<foo\\>", E, "foox foo", 0); 
	/* flags */
	one("HeLLo", REG_ICASE, "say hello", 0); one("[a-z]+", E | REG_ICASE, "12ABcd", 0); one("[^a]", E | REG_ICASE, "aAb", 0); 
	one("^b$", E, "a\nb\nc", 0); one("^b$", E | REG_NEWLINE, "a\nb\nc", 0); one("a.b", E, "a\nb", 0); one("a.b", E | REG_NEWLINE, "a\nb", 0); one("a[^x]b", E, "a\nb", 0); one("a[^x]b", E | REG_NEWLINE, "a\nb", 0);
	one("a\nb", E | REG_NEWLINE, "a\nb", 0); one("$", E | REG_NEWLINE, "ab\ncd", 0); one("^", E | REG_NEWLINE, "ab\ncd", REG_NOTBOL); one("c$", E | REG_NEWLINE, "abc\nd", REG_NOTEOL);
	one("^a", E, "abc", REG_NOTBOL); one("c$", E, "abc", REG_NOTEOL); one("a|^b", E, "ba", REG_NOTBOL);
	one("b+", E | REG_NOSUB, "abbb", 0); one("cd", E, "abcdefgh", REG_STARTEND); one("^cd", E, "abcdefgh", REG_STARTEND); one("ef$", E, "abcdefgh", REG_STARTEND); one("ab", E, "abcdefgh", REG_STARTEND); one("gh", E, "abcdefgh", REG_STARTEND);
	/* UTF-8 */
	setlocale(LC_ALL, "C.UTF-8");
	one("^.$", E, "\xc3\xa9", 0); one("^..$", E, "\xc3\xa9", 0); one("[\xc3\xa9\xc3\xa8]+", E, "x\xc3\xa8\xc3\xa9y", 0); one("\xc3\xa9+", E, "\xc3\xa9\xc3\xa9", 0); one("[^a]", E, "a\xe2\x82\xac", 0);
	one("\xc3\x89T\xc3\x89", REG_ICASE, "\xc3\xa9t\xc3\xa9", 0); one("[[:alpha:]]+", E, "1\xc3\xa9\xce\xb1\xd0\xb6 2", 0); one("[[:upper:]]", E, "a\xc3\x89", 0); one("\\w+", E, " \xc3\xa9t\xc3\xa9 ", 0); one("[\xce\xb1\xce\xb2\xce\xb3]+", E, "x\xce\xb2\xce\xb3y", 0);
	one("a.c", E, "a\xff" "c", 0); one("\xf0\x9f\x98\x80{2}", E, "\xf0\x9f\x98\x80\xf0\x9f\x98\x80", 0);
	setlocale(LC_ALL, "C");
	/* a megabyte */
	int n = 1 << 20; char *big = malloc(n + 8); memset(big, 'a', n); strcpy(big + n, "bcz");
	static const char *bp[] = { "bcz", "a*bcz", "^a+bc", "[^a]{2}z$", "a{3}b" };
	for (int i = 0; i < 5; i++) {
		regex_t re; regmatch_t m[3] = {{0}}; int e = regcomp(&re, bp[i], E); e = e ? e : regexec(&re, big, 3, m, 0);
		printf("big /%s/: %s (%d,%d) (%d,%d)\n", bp[i], code(e), (int)m[0].rm_so, (int)m[0].rm_eo, (int)m[1].rm_so, (int)m[1].rm_eo); regfree(&re);
	}
	{ regex_t re; int count = 0, off = 0; regmatch_t m; regcomp(&re, "a{250}", E | REG_NEWLINE);
		big[n] = 0; while (!regexec(&re, big + off, 1, &m, off ? REG_NOTBOL : 0) && m.rm_eo > 0 && count < 100) off += m.rm_eo, count++;
		printf("a{250} found %d times, at %d\n", count, off); regfree(&re); }
	/* many matches over many lines */
	{ regex_t re; regmatch_t m; int count = 0; size_t off = 0; for (int i = 0; i < n; i += 64) big[i] = '\n'; regcomp(&re, "^a+$", E | REG_NEWLINE);
		while (count < 20000 && !regexec(&re, big + off, 1, &m, 0) && m.rm_eo > m.rm_so) off += m.rm_eo, count++;
		printf("lines: %d\n", count); regfree(&re); }
	free(big);
	/* messages */
	static const int errs[] = { 0, REG_NOMATCH, REG_BADPAT, REG_ECOLLATE, REG_ECTYPE, REG_EESCAPE, REG_ESUBREG, REG_EBRACK, REG_EPAREN, REG_EBRACE, REG_BADBR, REG_ERANGE, REG_ESPACE, REG_BADRPT };
	for (int i = 0; i < 14; i++) {
		char b[128]; size_t need = regerror(errs[i], 0, 0, 0), got = regerror(errs[i], 0, b, sizeof b);
		printf("%s: %d %d\n", code(errs[i]), need == got && got == strlen(b) + 1, got > 1);
	}
	{ char b[8] = "#######"; size_t need = regerror(REG_EPAREN, 0, b, 4); printf("short: %d %zu %c\n", need > 4, strlen(b), b[4]); b[0] = '#'; regerror(REG_EPAREN, 0, b, 0); printf("zero: %c\n", b[0]); }
	/* what regfree gives back is used again: the heap does not grow with the number of expressions */
	{ char *before = malloc(100); for (int i = 0; i < 4000; i++) { regex_t re; if (regcomp(&re, "(abcdefgh|ijklmnop){20}[[:alpha:]]{50}", E)) return 1; regfree(&re); }
		char *after = malloc(100); printf("freed: %d\n", llabs((long long)(after - before)) < 32000000); }
	/* compile and free many times; one expression used from four threads */
	for (int i = 0; i < 3000; i++) { regex_t re; if (regcomp(&re, "^([a-z]+)[[:space:]]*=[[:space:]]*(.*)$", E)) return 1; regfree(&re); }
	regex_t re; regcomp(&re, "^([a-z]+)[[:space:]]*=[[:space:]]*(.*)$", E);
	pthread_t t[4]; for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, thread, &re);
	for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); printf("thread %d: %ld wrong\n", i, (long)r); }
	regfree(&re);
	return 0;
}
