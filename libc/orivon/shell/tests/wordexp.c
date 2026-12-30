// wordexp(): words, variables, patterns, arithmetic, command substitution and what it refuses.
// covers: f:chdir
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <wordexp.h>

static const char *name(int r)
{
	return r == 0 ? "0" : r == WRDE_BADCHAR ? "BADCHAR" : r == WRDE_CMDSUB ? "CMDSUB" : r == WRDE_SYNTAX ? "SYNTAX" : r == WRDE_BADVAL ? "BADVAL" : "other";
}

static void show(const char *words, int flags)
{
	wordexp_t we = { 0 };
	if (flags & WRDE_DOOFFS) we.we_offs = 2;
	int r = wordexp(words, &we, flags);
	printf("%s -> %s", words, name(r));
	if (r == 0) {
		for (size_t i = 0; i < we.we_wordc; i++) printf(" [%s]", we.we_wordv[we.we_offs + i]);
		wordfree(&we);
	}
	printf("\n");
}

int main(void)
{
	setenv("NAME", "two words", 1);
	setenv("HOME", "/tmp", 1);
	if (chdir("/tmp")) return 1;
	fclose(fopen("wx-a.txt", "w"));
	fclose(fopen("wx-b.txt", "w"));
	show("one two  three", 0);
	show("$NAME", 0);
	show("\"$NAME\" 'and $NAME'", 0);
	show("~/x", 0);
	show("wx-*.txt", 0);
	show("$((6*7))", 0);
	show("$(echo sub) `echo back`", 0);
	show("$(echo no)", WRDE_NOCMD);
	show("a | b", 0);
	show("'unclosed", 0);
	show("kept here", WRDE_DOOFFS);
	wordexp_t we = { 0 };
	wordexp("a b", &we, 0);
	wordexp("c", &we, WRDE_APPEND);
	printf("append: %zu %s\n", we.we_wordc, we.we_wordv[2]);
	wordfree(&we);
	unlink("wx-a.txt");
	unlink("wx-b.txt");
	return 0;
}
