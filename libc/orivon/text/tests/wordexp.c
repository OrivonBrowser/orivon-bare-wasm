// covers: f:wordexp f:wordfree
#include <wordexp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

static const char *code(int e) { return e == 0 ? "0" : e == WRDE_BADCHAR ? "BADCHAR" : e == WRDE_BADVAL ? "BADVAL" : e == WRDE_CMDSUB ? "CMDSUB" : e == WRDE_NOSPACE ? "NOSPACE" : e == WRDE_SYNTAX ? "SYNTAX" : "other"; }
static void show(const char *s, int flags) {
	wordexp_t w; memset(&w, 0, sizeof w);
	printf("[%s] %d:", s, flags);
	int e = wordexp(s, &w, flags);
	printf(" %s", code(e));
	if (!e) { printf(" n=%zu", w.we_wordc); for (size_t i = 0; i < w.we_wordc; i++) printf(" <%s>", w.we_wordv[i]); printf(" end=%d", w.we_wordv[w.we_wordc] == 0); wordfree(&w); }
	printf("\n");
}
int main(void) {
	mkdir("d", 0755); chdir("d");
	static const char *f[] = { "a.c", "b.c", "c.h", ".hidden", "sp ace.c" };
	for (int i = 0; i < 5; i++) close(open(f[i], O_CREAT | O_WRONLY, 0644));
	mkdir("sub", 0755); close(open("sub/x.c", O_CREAT | O_WRONLY, 0644));
	setenv("V", "one  two", 1); setenv("E", "", 1); setenv("HOME", "/home/u", 1); setenv("G", "*.c", 1); unsetenv("U"); unsetenv("IFS");
	static const char *c[] = { "", "  ", "a b  c", "'a b' \"c d\" e\\ f", "$V", "\"$V\"", "${V}x", "x$E", "$E", "$U", "${U}", "~", "~/x", "a~", "\"~\"", "x=~", "*.c", "\"*.c\"", "\\*.c", "?.h", "[ab].c", "*.none", ".*hid*", "sub/*.c", "*/x.c", "$G", "\"$G\"",
		"$((1+2*3))", "$(( (4-1) / 3 ))", "${#V}", "${U:-def ault}", "\"${U:-def ault}\"", "${V:+yes}", "${U:=set}", "${V%two}", "${V#one}", "a|b", "a;b", "a&b", "a<b", "a>b", "(a)", "a)", "{a}", "{", "a\nb", "'unterminated", "\"unterminated", "end\\", "${", "$", "a$", "\\$V", "'$V'", "a#b", "#x y", "'|;&<>(){}'", "\"a|b\"" };
	for (int i = 0; i < (int)(sizeof c / sizeof *c); i++) show(c[i], 0);
	show("$U", WRDE_UNDEF); show("${U:-d}", WRDE_UNDEF); show("$V $U", WRDE_UNDEF);
	show("$(echo hi)", WRDE_NOCMD); show("`echo hi`", WRDE_NOCMD); show("\"$(echo hi)\"", WRDE_NOCMD); show("'$(echo hi)'", WRDE_NOCMD); show("$((2+2))", WRDE_NOCMD);
	setenv("IFS", ":", 1); setenv("P", "a:b::c", 1); show("$P", 0); unsetenv("IFS");
	/* offsets, appending and reuse */
	wordexp_t w; memset(&w, 0, sizeof w); w.we_offs = 2;
	int e = wordexp("x y", &w, WRDE_DOOFFS);
	printf("offs: %s n=%zu %d %d %s %s %d\n", code(e), w.we_wordc, w.we_wordv[0] == 0, w.we_wordv[1] == 0, w.we_wordv[2], w.we_wordv[3], w.we_wordv[4] == 0);
	e = wordexp("z *.c", &w, WRDE_DOOFFS | WRDE_APPEND);
	printf("append: %s n=%zu", code(e), w.we_wordc); for (size_t i = 2; i < 2 + w.we_wordc; i++) printf(" <%s>", w.we_wordv[i]); printf("\n");
	e = wordexp("new", &w, WRDE_REUSE | WRDE_DOOFFS);
	printf("reuse: %s n=%zu %s\n", code(e), w.we_wordc, w.we_wordv[2]);
	wordfree(&w);
	for (int i = 0; i < 40; i++) { memset(&w, 0, sizeof w); if (wordexp("$V *.c ~ lit", &w, 0)) printf("failed at %d\n", i); wordfree(&w); }
	{ char *before = malloc(100); for (int i = 0; i < 3000; i++) { memset(&w, 0, sizeof w); wordexp("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa b c d e f g h", &w, 0); wordfree(&w); }
		char *after = malloc(100); printf("freed: %d\n", llabs((long long)(after - before)) < 1000000); }
	memset(&w, 0, sizeof w);
	char many[4000] = ""; for (int i = 0; i < 900; i++) strcat(many, "w ");
	e = wordexp(many, &w, 0); printf("many: %s %zu\n", code(e), e ? 0 : w.we_wordc); wordfree(&w);
	/* command substitution needs a shell, which this run may or may not have */
	setenv("PATH", "/usr/bin:/bin", 1);
	for (int i = 0; i < 5; i++) unlink(f[i]);
	unlink("sub/x.c"); rmdir("sub"); chdir(".."); rmdir("d");
	return 0;
}
