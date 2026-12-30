// covers: f:regexec f:regcomp
// The match is the leftmost one, and of those the longest, also where a counted repeat or an optional piece comes before
// two groups that may be empty.
#include <regex.h>
#include <stdio.h>

int main(void) {
  static const char *cases[][2] = {
    { ".a{1,2}(b*)(b*)", "bbaaabbb" }, { ".(a|b)(a|b)(b*)(b*)", "abaaba" }, { "b?(a|b)[ab](b*)(b*)", "abababx" },
    { "[^a][^a](b*)(b*)(b*)b?", "bbxb" }, { "a.(a|)(a)(b*)(b*)", "baaaaaba" }, { "ab|b?b(a|)(b*)", " abb ba " },
    { "(a*)b[^a](a+|b)*(b*)", "bb aabbb" }, { "(b*)(b*)a(a)(b*)(b*)", "xaaabbaab" }, { "x?.(a|b)b?(b*)(b*)", "aaabb" },
    { "a{1,2}(b*)(b*)", "xxaaabbb" }, { "(a|ab)(c|bcd)(d*)", "abcd" }, { "(a{2,3})(a*)", "xaaaaaaa" },
  };
  for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
    regex_t pattern;
    regmatch_t match[1];
    if (regcomp(&pattern, cases[i][0], REG_EXTENDED)) { printf("%s: does not compile\n", cases[i][0]); continue; }
    if (regexec(&pattern, cases[i][1], 1, match, 0)) printf("%s: no match\n", cases[i][0]);
    else printf("%s in '%s': %d..%d\n", cases[i][0], cases[i][1], (int)match[0].rm_so, (int)match[0].rm_eo);
    regfree(&pattern);
  }
  return 0;
}
