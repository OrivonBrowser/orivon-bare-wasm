// covers: f:regcomp f:regexec h:regex.h
// Back references as grep, sed and awk patterns use them: the match found, whatever the search tried first; text of several bytes a character;
// REG_ICASE; GNU's anchors of the whole text; repeats past 255. Then patterns made by rule, for each of which Linux says where the match is.
#include <locale.h>
#include <regex.h>
#include <stdio.h>
#include <string.h>

static void one(int flags, const char *re, const char *text, int eflags) {
  regex_t r;
  regmatch_t m[4];
  int e = regcomp(&r, re, flags);
  if (e) { printf("%s: refused %d\n", re, e == REG_ESUBREG ? 1 : 2); return; }
  e = regexec(&r, text, 4, m, eflags);
  printf("%s on \"%s\"%s:", re, text, flags & REG_ICASE ? " i" : "");
  if (e) puts(" none");
  else { for (int i = 0; i < 4 && i <= (int)r.re_nsub; i++) printf(" %d-%d", (int)m[i].rm_so, (int)m[i].rm_eo); puts(""); }
  regfree(&r);
}

static unsigned long long seed = 42;
static int pick(int n) { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (seed >> 33) % n; }
static char *put(char *p, const char *s) { return stpcpy(p, s); }

int main(void) {
  printf("locale %d\n", setlocale(LC_ALL, "C.UTF-8") != 0);
  const int E = REG_EXTENDED, I = REG_ICASE, N = REG_NEWLINE;
  one(E, "(.+) \\1", "say hello hello now", 0);
  one(0, "\\(.\\+\\) \\1", "say hello hello now", 0);
  one(E, "(\\w+) \\1", "say hello hello now", 0);
  one(E, "(.+) \\1", "hello hello now", 0);
  one(E, "(.*) \\1$", "a b c b c", 0);
  one(E, "^(.*)\\1$", "abcabc", 0);
  one(E, "^(.*)\\1$", "abcabd", 0);
  one(E, "(.)(.).\\2\\1", "xx level xx", 0);
  one(E, "(a+)b\\1", "aaabaaab", 0);
  one(E, "([a-z]+)-\\1", "ab-abc-abc-abc", 0);
  one(E, "(a*)\\1b", "aab", 0);
  one(E, "(a*)\\1", "", 0);
  one(E, "(x?)\\1y", "ay", 0);
  one(E, "(.)\\1{3}", "abbbbc", 0);
  one(0, "\\(ab\\)\\1", "abAB", 0);
  one(I, "\\(ab\\)\\1", "abAB", 0);
  one(E | I, "(.+) \\1", "Say The the end", 0);
  one(E | I, "(ä)\\1", "xÄäx", 0);
  one(E, "(é.)=\\1", "né né=né é =é é=é ", 0);
  one(E, "(.)\\1", "日本本", 0);
  one(E, "b(.)\\1", "ééb日日", 0);
  one(E, "(日本) \\1", "これ 日本 日本 です", 0);
  one(E, "(é)x\\1$", "éxéxé", 0);
  one(E | N, "^(.*)$\n^\\1$", "one\ntwo\ntwo\nthree", 0);
  one(E, "(a)\\2", "aa", 0);
  one(E, "\\`ab", "abab", 0); one(E, "\\`b", "ab", 0); one(E, "b\\'", "abab", 0); one(E, "a\\'", "ab", 0);
  one(E | N, "\\`b", "a\nb", 0); one(E | N, "^b", "a\nb", 0); one(E | N, "a\\'", "a\nb", 0); one(E | N, "a$", "a\nb", 0);
  one(E, "\\`a", "a", REG_NOTBOL); one(E, "^a", "a", REG_NOTBOL); one(E, "a\\'", "a", REG_NOTEOL); one(E, "a$", "a", REG_NOTEOL);
  one(0, "\\`a.*b\\'", "a b", 0);
  char many[1024]; memset(many, 'a', 1000); many[1000] = 0;
  regex_t r; regmatch_t m[1];
  const char *counts[] = { "a{255}", "a{256}", "a{999,}", "a{300,400}", "^a{1000}$", "^a{1001}", "a{32768}" };
  for (int i = 0; i < 7; i++) {
    int e = regcomp(&r, counts[i], E);
    printf("%s: ", counts[i]);
    if (e) { puts("refused"); continue; }
    if (regexec(&r, many, 1, m, 0)) puts("none"); else printf("%d-%d\n", (int)m[0].rm_so, (int)m[0].rm_eo);
    regfree(&r);
  }

  /* One group or two, each referred to once or twice, on short texts of two letters: where the whole match is. */
  for (int i = 0; i < 400; i++) {
    static const char *atoms[] = { "a", "b", ".", "[ab]", "(a|b)", "(ab|a)", "(a*)", "(.+)", "(b?)", "(.*)", "(a.)" };
    static const char *ends[] = { "", "", "", "*", "+", "?" };
    char re[128], text[16], *p = re;
    int groups = 0, parts = 2 + pick(4);
    if (!pick(6)) p = put(p, "^");
    for (int k = 0; k < parts; k++) {
      if (groups && !pick(2)) { p += sprintf(p, "\\%d", 1 + pick(groups)); continue; }
      int a = pick(11);
      p = put(p, atoms[a]);
      if (a >= 4) groups++; else p = put(p, ends[pick(6)]);
    }
    if (!groups) continue;
    if (!strchr(re, '\\')) p += sprintf(p, "\\%d", groups);
    if (!pick(6)) p = put(p, "$");
    int n = pick(10);
    for (int k = 0; k < n; k++) text[k] = pick(5) ? "ab"[pick(2)] : 'c';
    text[n] = 0;
    int e = regcomp(&r, re, E);
    if (e) { printf("%s refused\n", re); continue; }
    e = regexec(&r, text, 1, m, 0);
    if (e) printf("%s %s none\n", re, text); else printf("%s %s %d-%d\n", re, text, (int)m[0].rm_so, (int)m[0].rm_eo);
    regfree(&r);
  }
  return 0;
}
