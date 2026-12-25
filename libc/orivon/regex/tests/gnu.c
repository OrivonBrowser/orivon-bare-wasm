// glibc's own regular expression functions, in the syntaxes programs ask for, and REG_STARTEND.
#define _GNU_SOURCE
#include <ctype.h>
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void show(const char *name, int at, const struct re_registers *regs) {
  printf("%s: %d", name, at);
  if (regs && at >= 0)
    for (unsigned i = 0; i < regs->num_regs && regs->start[i] >= 0; i++) printf(" (%d,%d)", regs->start[i], regs->end[i]);
  putchar('\n');
}

static void try(reg_syntax_t syntax, const char *pattern, const char *text) {
  struct re_pattern_buffer buffer = {0};
  struct re_registers regs = {0};
  re_set_syntax(syntax);
  const char *error = re_compile_pattern(pattern, strlen(pattern), &buffer);
  if (error) {
    printf("'%s' on '%s': refused\n", pattern, text);
    return;
  }
  int length = strlen(text);
  int at = re_search(&buffer, text, length, 0, length, &regs);
  printf("'%s' on '%s' (%zu groups): ", pattern, text, buffer.re_nsub);
  show("search", at, &regs);
  printf("  match at 0: %d, back: %d\n", re_match(&buffer, text, length, 0, 0),
         re_search(&buffer, text, length, length, -length, 0));
  buffer.buffer = 0;
  buffer.allocated = 0;
}

int main(void) {
  reg_syntax_t all[] = {RE_SYNTAX_EMACS, RE_SYNTAX_POSIX_BASIC, RE_SYNTAX_POSIX_EXTENDED, RE_SYNTAX_GREP,
                        RE_SYNTAX_EGREP, RE_SYNTAX_AWK};
  const char *patterns[] = {"a+b?", "\\(a\\|b\\)c", "(a|b)c", "a{2,3}", "a\\{2,3\\}", "^ab$", "x^y$z", "[[:digit:]]+",
                            "[^a-c]+", "\\w+ \\W", "\\<cat\\>", "a.c", "*a", "\\(a\\)\\1", "[]a-]+", "a**", "foo|bar"};
  const char *texts[] = {"xxaab bc a+b?", "ac bc (a|b)c aa a{2,3}", "ab", "x^y$z 12 ab\ncat scatter cat\n a\nc abc *a aaaa -]foo|bar"};
  for (unsigned s = 0; s < sizeof all / sizeof *all; s++) {
    printf("syntax %u\n", s);
    for (unsigned p = 0; p < sizeof patterns / sizeof *patterns; p++)
      for (unsigned t = 0; t < sizeof texts / sizeof *texts; t++) try(all[s], patterns[p], texts[t]);
  }

  re_set_syntax(RE_SYNTAX_POSIX_EXTENDED);
  struct re_pattern_buffer buffer = {0};
  unsigned char lower[256];
  for (int i = 0; i < 256; i++) lower[i] = tolower(i);
  buffer.translate = lower;
  printf("compiled: %d\n", re_compile_pattern("He(L+)o", 7, &buffer) == 0);
  show("translated", re_search(&buffer, "say HELLO", 9, 0, 9, 0), 0);
  buffer.translate = 0;
  buffer.buffer = 0;
  buffer.allocated = 0;
  re_compile_pattern("b+", 2, &buffer);
  struct re_registers regs = {0};
  show("in two parts", re_search_2(&buffer, "aab", 3, "bbc", 3, 0, 6, &regs, 6), &regs);
  show("stopped", re_search_2(&buffer, "aab", 3, "bbc", 3, 0, 6, &regs, 4), &regs);
  show("match_2", re_match_2(&buffer, "aab", 3, "bbc", 3, 2, 0, 6), 0);
  show("not ended", re_search(&buffer, "xbbby", 3, 0, 3, &regs), &regs);
  show("from the end", re_search(&buffer, "bb bb", 5, 5, -5, &regs), &regs);
  show("out of range", re_search(&buffer, "aaabb", 5, 0, 2, 0), 0);
  buffer.buffer = 0;
  buffer.allocated = 0;
  printf("error: %d\n", re_compile_pattern("a(", 2, &buffer) != 0);

  regex_t posix;
  regmatch_t m[2];
  regcomp(&posix, "^b(c*)$", REG_EXTENDED);
  m[0].rm_so = 1;
  m[0].rm_eo = 4;
  int status = regexec(&posix, "abccd", 2, m, REG_STARTEND);
  printf("startend: %d\n", status);
  regfree(&posix);
  regcomp(&posix, "b(c*)", REG_EXTENDED);
  m[0].rm_so = 1;
  m[0].rm_eo = 3;
  status = regexec(&posix, "abccd", 2, m, REG_STARTEND);
  printf("startend: %d (%d,%d) (%d,%d)\n", status, (int)m[0].rm_so, (int)m[0].rm_eo, (int)m[1].rm_so, (int)m[1].rm_eo);
  regfree(&posix);
  return 0;
}
