// Message catalogues as gencat writes them.
// covers: f:catclose f:catgets
#include <nl_types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include "catalogue.h"

int main(void)
{
	FILE *f = fopen("messages.cat", "w");
	fwrite(messages, 1, sizeof messages, f);
	fclose(f);
	nl_catd c = catopen("./messages.cat", 0);
	printf("opened %d\n", c != (nl_catd)-1);
	if (c == (nl_catd)-1) return 1;
	printf("%s | %s | %s\n", catgets(c, 1, 1, "no"), catgets(c, 1, 2, "no"), catgets(c, 3, 5, "no"));
	errno = 0;
	printf("%s\n", catgets(c, 1, 9, "fallback"));
	printf("%s\n", catgets(c, 2, 1, "fallback"));
	printf("closed %d\n", catclose(c));

	errno = 0;
	int missing = catopen("./none.cat", 0) == (nl_catd)-1;
	int why = errno;
	printf("missing %d %d\n", missing, why == ENOENT);
	printf("default %s\n", catgets((nl_catd)-1, 1, 1, "given"));
	setenv("NLSPATH", "./%N.cat", 1);
	c = catopen("messages", 0);
	printf("by NLSPATH %d %s\n", c != (nl_catd)-1, c == (nl_catd)-1 ? "-" : catgets(c, 1, 1, "no"));
	unlink("messages.cat");
	return 0;
}
