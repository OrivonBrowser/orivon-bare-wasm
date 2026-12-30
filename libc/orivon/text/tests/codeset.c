// covers: f:bind_textdomain_codeset
// linux: no, the table's sentence: UTF-8 is the one codeset here, another is refused with EINVAL (Linux converts into it).
#include <libintl.h>
#include <stdio.h>
#include <errno.h>

static const char *nul(const char *s) { return s ? s : "(null)"; }

int main(void) {
	printf("unset: %s\n", nul(bind_textdomain_codeset("d", 0)));
	printf("UTF-8: %s\n", nul(bind_textdomain_codeset("d", "UTF-8")));
	printf("utf8: %s\n", nul(bind_textdomain_codeset("d", "utf8")));
	static const char *other[] = { "ISO-8859-1", "ASCII", "UTF-16", "latin1", "" };
	for (int i = 0; i < 5; i++) {
		errno = 0;
		const char *r = bind_textdomain_codeset("d", other[i]);
		printf("'%s': %s %s\n", other[i], nul(r), errno == EINVAL ? "EINVAL" : "0");
	}
	printf("null asks: %s\n", nul(bind_textdomain_codeset("d", 0)));
	return 0;
}
