// What wordexp makes of words, beside what Linux makes of them.
// build: fork
// covers: f:chdir f:wordexp
#include <wordexp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

static void show(const char *words, int flags)
{
	wordexp_t w;
	int e = wordexp(words, &w, flags);
	printf("[%s] ", words);
	if (e) {
		printf("error %d\n", e);
		return;
	}
	printf("%zu:", w.we_wordc);
	for (size_t i = 0; i < w.we_wordc; i++) printf(" <%s>", w.we_wordv[i]);
	printf("%s\n", w.we_wordv[w.we_wordc] ? " unterminated" : "");
	wordfree(&w);
}

int main(void)
{
	mkdir("d", 0700);
	if (chdir("d")) return 1;
	close(open("one.txt", O_CREAT | O_WRONLY, 0600));
	close(open("two.txt", O_CREAT | O_WRONLY, 0600));
	close(open("a b.log", O_CREAT | O_WRONLY, 0600));
	setenv("HOME", "/home/someone", 1);
	setenv("V", "a b  c", 1);
	setenv("P", "one.two.three", 1);
	setenv("EMPTY", "", 1);
	setenv("G", "*.txt", 1);
	unsetenv("NO");
	static const char *const cases[] = {
		"", "  ", "one two\tthree", "'a b' \"c d\" e\\ f", "a\"b\"'c'", "\"\" ''", "~", "~/x", "a~b", "'~'", "~no-such-user", "x=~",
		"$V", "\"$V\"", "x${V}y", "$NO", "\"$NO\"", "a$NO", "${#V}", "${NO:-d e}", "\"${NO:-d e}\"", "${EMPTY-x}", "${EMPTY:-x}",
		"${V:+set}", "${NO+set}", "${P#*.}", "${P##*.}", "${P%.*}", "${P%%.*}", "${P#\"one\"}", "$", "a$", "\\$V", "'$V'",
		"*.txt", "\"*.txt\"", "*.none", "$G", "\"$G\"", "*.log", "\\*.txt", "[ot]*", "$((1+2*3))", "$(( (4-1) * 2 ))",
		"$((10/3))", "$((-2+1))", "a|b", "a;b", "a&b", "a<b", "a>b", "(a)", "{a}", "a\nb", "\"a|b\"", "'", "\"",
		"${", "$(", "`x", "a\\", "#no comment",
	};
	for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) show(cases[i], 0);
	show("$NO", WRDE_UNDEF);
	show("$(echo x)", WRDE_NOCMD);
	show("`echo x`", WRDE_NOCMD);
	show("\"$(echo x)\"", WRDE_NOCMD);
	show("$((1+1))", WRDE_NOCMD);
	show("${NO:?missing}", 0);
	show("${NO:=made} $NO", 0);
	setenv("IFS", ":", 1);
	setenv("L", "a::b:c ", 1);
	show("$L", 0);
	show("x:y $L", 0);
	setenv("IFS", " :", 1);
	setenv("L", " a : b  c :: d ", 1);
	show("$L", 0);
	unsetenv("IFS");

	wordexp_t w = { .we_offs = 2 };
	printf("offs %d", wordexp("a b", &w, WRDE_DOOFFS));
	printf(" %d", wordexp("c", &w, WRDE_DOOFFS | WRDE_APPEND));
	printf(" %zu %d %s %s %s %d\n", w.we_wordc, !w.we_wordv[0] && !w.we_wordv[1], w.we_wordv[2], w.we_wordv[3], w.we_wordv[4],
		!w.we_wordv[5]);
	printf("reuse %d", wordexp("z", &w, WRDE_DOOFFS | WRDE_REUSE));
	printf(" %zu %s\n", w.we_wordc, w.we_wordv[2]);
	wordfree(&w);
	return 0;
}
