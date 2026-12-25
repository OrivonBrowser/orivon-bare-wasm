// The names glibc's iconv_open takes: a suffix saying what to do with the unrepresentable, and the C locale's own name.
#include <iconv.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
	const char *to[] = { "UTF-8//TRANSLIT", "ASCII//TRANSLIT", "ASCII//IGNORE", "ANSI_X3.4-1968", "ISO-8859-1//TRANSLIT", "NOSUCH//TRANSLIT" };
	setlocale(LC_ALL, "C.UTF-8");
	for (int i = 0; i < 6; i++) {
		iconv_t c = iconv_open(to[i], "UTF-8");
		printf("%s %s\n", to[i], c == (iconv_t)-1 ? "refused" : "opened");
		if (c == (iconv_t)-1) continue;
		char in[] = "plain text", out[64], *from = in, *into = out;
		size_t have = strlen(in), room = sizeof out;
		iconv(c, &from, &have, &into, &room);
		printf("%.*s\n", (int)(into - out), out);
		iconv_close(c);
	}
	return 0;
}
