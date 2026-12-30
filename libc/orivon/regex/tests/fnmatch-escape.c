// A backslash inside a bracket takes the meaning from the character after it, as glibc reads it: shells and find hand
// fnmatch() such patterns.
// covers: f:fnmatch
#include <fnmatch.h>
#include <stdio.h>

int main(void)
{
	static const char *const cases[][2] = {
		{"[a\\-c]", "-"}, {"[a\\-c]", "b"}, {"[a\\-c]", "c"}, {"[\\]]", "]"}, {"[\\]]", "a"}, {"[\\]a]", "a"},
		{"[\\\\]", "\\"}, {"[\\!a]", "!"}, {"[!\\]]", "]"}, {"[!\\]]", "x"}, {"[a-\\c]", "b"}, {"[\\a-c]", "b"}, {"x[\\]y", "x]y"},
	};
	for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++)
		printf("%s %s: %d, no escape %d\n", cases[i][0], cases[i][1], !fnmatch(cases[i][0], cases[i][1], 0),
		       !fnmatch(cases[i][0], cases[i][1], FNM_NOESCAPE));
	return 0;
}
