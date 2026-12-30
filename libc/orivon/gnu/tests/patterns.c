// glob's braces and its other GNU flags, and fnmatch's groups: many made-up patterns against what Linux answers.
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void show(const char *pattern, int flags)
{
	glob_t g;
	memset(&g, 0, sizeof g);
	int r = glob(pattern, flags, 0, &g);
	printf("%-22s %4x: %d %d", pattern, flags, r, (int)g.gl_pathc);
	if (!r) {
		for (size_t i = 0; i < g.gl_pathc; i++) printf(" %s", g.gl_pathv[i]);
		// Which part of a pattern counts for the flag is glibc's affair where there are folders, backslashes or braces.
		if (!strpbrk(pattern, "/\\{")) printf(" magic %d", !!(g.gl_flags & GLOB_MAGCHAR));
		globfree(&g);
	}
	printf("\n");
}

static unsigned seed = 7;
static unsigned next(unsigned below)
{
	seed = seed * 1103515245u + 12345u;
	return (seed >> 8) % below;
}

static int opened, closed, listed, asked;
static struct dirent entry;
static int place;
static void *my_open(const char *path) { opened++, place = 0; return strcmp(path, "/made/") && strcmp(path, "/made") ? 0 : &place; }
static struct dirent *my_read(void *dir)
{
	static const char *names[] = { "one.x", "two.y", "three.x" };
	listed++;
	if (place == 3) return 0;
	memset(&entry, 0, sizeof entry);
	entry.d_ino = 1 + place;
	entry.d_type = DT_UNKNOWN;
	strcpy(entry.d_name, names[place++]);
	return &entry;
}
static void my_close(void *dir) { closed++; }
static int my_stat(const char *path, struct stat *st) { asked++; memset(st, 0, sizeof *st); st->st_mode = S_IFREG; return 0; }

int main(void)
{
	char dir[] = "patterns.XXXXXX";
	if (!mkdtemp(dir) || chdir(dir)) return 1;
	static const char *files[] = { "a.c", "a.h", "b.c", "b.h", "c.txt", ".hidden", "x{y", "a,b", "z" };
	for (int i = 0; i < 9; i++) close(open(files[i], O_CREAT | O_WRONLY, 0644));
	mkdir("sub", 0755), mkdir("sea", 0755), mkdir("sub/in", 0755);
	close(open("sub/a.c", O_CREAT | O_WRONLY, 0644));
	static const char *patterns[] = { "{a,b}.c", "{b,a}.{h,c}", "*.{c,txt}", "{sub,sea}/*", "{a,b", "a.c}", "{}", "x{}y", "{a.c}", "{,a.}c", "x\\{y", "{a\\,b,z}", "{a,{b,c}}.*",
		"{no,none}", "none", "no*", "s*", "{s*,z}", "z", "x{y", "{a.*,b.*}", "s*/", "*/a.c", "{sub/{in,a.c},z}" };
	static const int flags[] = { GLOB_BRACE, GLOB_BRACE | GLOB_NOCHECK, GLOB_BRACE | GLOB_NOMAGIC, GLOB_NOMAGIC, GLOB_BRACE | GLOB_MARK, GLOB_ONLYDIR, GLOB_BRACE | GLOB_NOESCAPE, 0 };
	for (int k = 0; k < 8; k++) for (int i = 0; i < 24; i++) {
		// An escaped brace is no pattern here, so a file named by one is found; glibc lists the folder for it.
		if (i == 10 && flags[k] == GLOB_ONLYDIR) continue;
		show(patterns[i], flags[k]);
	}
	glob_t g;
	memset(&g, 0, sizeof g);
	g.gl_offs = 2;
	int r = glob("{a,b}.c", GLOB_BRACE | GLOB_DOOFFS, 0, &g);
	int q = glob("*.h", GLOB_APPEND | GLOB_DOOFFS, 0, &g);
	printf("offsets %d %d %d %d %s %s %s %d\n", r, q, (int)g.gl_pathc, !g.gl_pathv[0] && !g.gl_pathv[1], g.gl_pathv[2], g.gl_pathv[3], g.gl_pathv[5], !g.gl_pathv[6]);
	globfree(&g);
	memset(&g, 0, sizeof g);
	g.gl_opendir = my_open, g.gl_readdir = my_read, g.gl_closedir = my_close, g.gl_stat = my_stat, g.gl_lstat = my_stat;
	r = glob("/made/*.x", GLOB_ALTDIRFUNC, 0, &g);
	printf("own calls %d %d %s %s %d %d %d\n", r, (int)g.gl_pathc, r ? "" : g.gl_pathv[0], r ? "" : g.gl_pathv[1], opened > 0, listed == 4, opened == closed);
	if (!r) globfree(&g);
	printf("magic: ");
	static const char *asks[] = { "a", "a*", "a?", "[a]", "[a", "a]", "a\\*", "\\[a]", "" };
	for (int i = 0; i < 9; i++) printf("%d%d ", !!glob_pattern_p(asks[i], 1), !!glob_pattern_p(asks[i], 0));
	printf("\n");
	for (int i = 0; i < 9; i++) unlink(files[i]);
	unlink("sub/a.c"), rmdir("sub/in"), rmdir("sub"), rmdir("sea"), chdir(".."), rmdir(dir);

	static const char *tries[][2] = { { "@(a|b)c", "ac" }, { "@(a|b)c", "cc" }, { "?(a|b)c", "c" }, { "*(a|b)c", "ababc" }, { "+(a|b)c", "c" }, { "+(ab|c)", "abcab" },
		{ "!(a|b)", "c" }, { "!(a|b)", "a" }, { "!(a|b)", "ab" }, { "!(*.c)", "x.h" }, { "!(*.c)", "x.c" }, { "*.!(c|h)", "x.txt" }, { "a!(b)c", "abc" }, { "a!(b)c", "abbc" },
		{ "@(a", "@(a" }, { "@(a|(b))", "b" }, { "+([0-9]).?", "123.4" }, { "@([)|])", ")" }, { "@()", "" }, { "+(+(a)|b)", "aab" }, { "@(foo|f|fo)*(f|of+(o))", "foofoofo" } };
	for (int i = 0; i < 21; i++) printf("%s %s %d %d\n", tries[i][0], tries[i][1], fnmatch(tries[i][0], tries[i][1], FNM_EXTMATCH), fnmatch(tries[i][0], tries[i][1], 0));
	static const int fnm[] = { FNM_EXTMATCH, FNM_EXTMATCH | FNM_CASEFOLD, FNM_EXTMATCH | FNM_PATHNAME, FNM_EXTMATCH | FNM_PERIOD, FNM_EXTMATCH | FNM_PATHNAME | FNM_PERIOD };
	static const char *parts[] = { "a", "b", "A", "*", "?", "[ab]", "@(a|b)", "*(ab|a)", "+(b|A)", "?(a)", "!(b)", "!(a*|b)", "@(*|a)b", ".", "+(a|.)" };
	unsigned long long sum[5] = { 0 };
	int matched[5] = { 0 };
	for (int i = 0; i < 60000; i++) {
		char p[80] = "", s[12];
		for (int n = 1 + next(4); n; n--) strcat(p, parts[next(15)]);
		// glibc does not try the empty rest of a text for a group after a star.
		char *star = strchr(p, '*');
		if (star && strstr(star, "!(")) continue;
		int n = next(7);
		for (int k = 0; k < n; k++) s[k] = "abaAb."[next(6)];
		s[n] = 0;
		int which = next(5), m = !fnmatch(p, s, fnm[which]);
		matched[which] += m;
		sum[which] = sum[which] * 1099511628211ull + m + 1;
#ifdef EACH
		printf("%d %s %s %d\n", which, p, s, m);
#endif
	}
	for (int i = 0; i < 5; i++) printf("%x: %d matched %016llx\n", fnm[i], matched[i], sum[i]);
	return 0;
}
