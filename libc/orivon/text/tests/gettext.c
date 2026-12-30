// covers: f:gettext f:dgettext f:dcgettext f:ngettext f:dngettext f:dcngettext f:textdomain f:bindtextdomain f:bind_textdomain_codeset f:catopen f:catgets f:catclose
// A catalogue as msgfmt writes it, and one as gencat writes it, both made on Linux and shipped with the program.
// The Linux half needs the locales fr_FR.UTF-8 and en_US.UTF-8 (localedef makes them).
#include <libintl.h>
/* glibc turns these into other calls when it optimises. */
#undef gettext
#undef dgettext
#undef ngettext
#undef dngettext
#include <nl_types.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/stat.h>

static const unsigned char MO[494] = {222,18,4,149,0,0,0,0,6,0,0,0,28,0,0,0,76,0,0,0,11,0,0,0,124,0,0,0,0,0,0,0,168,0,0,0,16,0,0,0,169,0,0,0,46,0,0,0,186,0,0,0,5,0,0,0,233,0,0,0,9,0,0,0,239,0,0,0,5,0,0,0,249,0,0,0,157,0,0,0,255,0,0,0,21,0,0,0,157,1,0,0,31,0,0,0,179,1,0,0,7,0,0,0,211,1,0,0,6,0,0,0,219,1,0,0,11,0,0,0,226,1,0,0,1,0,0,0,0,0,0,0,0,0,0,0,3,0,0,0,0,0,0,0,4,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,5,0,0,0,6,0,0,0,0,37,100,32,102,105,108,101,0,37,100,32,102,105,108,101,115,0,97,32,108,111,110,103,32,109,101,115,115,97,103,101,32,119,105,116,104,32,115,101,118,101,114,97,108,32,108,105,110,101,115,10,115,101,99,111,110,100,32,108,105,110,101,10,0,104,101,108,108,111,0,109,101,110,117,4,79,112,101,110,0,119,111,114,108,100,0,67,111,110,116,101,110,116,45,84,121,112,101,58,32,116,101,120,116,47,112,108,97,105,110,59,32,99,104,97,114,115,101,116,61,85,84,70,45,56,10,80,108,117,114,97,108,45,70,111,114,109,115,58,32,110,112,108,117,114,97,108,115,61,51,59,32,112,108,117,114,97,108,61,40,110,37,49,48,61,61,49,32,38,38,32,110,37,49,48,48,33,61,49,49,32,63,32,48,32,58,32,110,37,49,48,62,61,50,32,38,38,32,110,37,49,48,60,61,52,32,38,38,32,40,110,37,49,48,48,60,49,48,32,124,124,32,110,37,49,48,48,62,61,50,48,41,32,63,32,49,32,58,32,50,41,59,10,0,37,100,32,111,110,101,0,37,100,32,102,101,119,0,37,100,32,109,97,110,121,0,117,110,32,108,111,110,103,32,109,101,115,115,97,103,101,10,100,101,117,120,105,101,109,101,32,108,105,103,110,101,10,0,98,111,110,106,111,117,114,0,79,117,118,114,105,114,0,109,111,110,100,101,32,195,169,226,130,172,0};
static const unsigned char CAT[277] = {222,8,4,150,3,0,0,0,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,0,0,0,1,0,0,0,0,0,0,0,4,0,0,0,2,0,0,0,10,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,2,0,0,0,33,0,0,0,2,0,0,0,1,0,0,0,19,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,5,0,0,0,43,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,0,0,0,1,0,0,0,0,0,0,0,4,0,0,0,2,0,0,0,10,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,2,0,0,0,33,0,0,0,2,0,0,0,1,0,0,0,19,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,5,0,0,0,43,0,0,0,0,0,0,0,0,0,0,0,0,116,104,105,114,100,32,115,101,116,0,32,113,117,111,116,101,100,32,0,102,105,114,115,116,32,109,101,115,115,97,103,101,0,115,101,99,111,110,100,32,195,169,0,102,105,102,116,104,0};

static const char *nul(const char *s) { return s ? s : "(null)"; }
static void put(const char *path, const void *p, size_t n) { FILE *f = fopen(path, "w"); if (!f) { printf("cannot write %s\n", path); exit(1); } fwrite(p, 1, n, f); fclose(f); }
static void all(const char *when) {
	printf("%s: %s | %s | %s | [%s] | %s\n", when, gettext("hello"), gettext("world"), gettext("absent"), gettext("empty"), gettext("a long message with several lines\nsecond line\n"));
	printf("  plurals:"); static const unsigned long n[] = { 0, 1, 2, 4, 5, 11, 12, 21, 22, 101, 111, 1000001 };
	for (int i = 0; i < 12; i++) { printf(" "); printf(ngettext("%d file", "%d files", n[i]), (int)n[i]); }
	printf("\n  context: %s %s\n", gettext("menu\004Open"), gettext("Open"));
}
static void *thread(void *arg) { long bad = 0; for (int i = 0; i < 2000; i++) { bad += strcmp(gettext("hello"), arg); bad += strcmp(dgettext("t", "hello"), arg); } return (void *)bad; }
int main(void) {
	mkdir("l", 0755);
	static const char *dirs[] = { "l/fr", "l/C.UTF-8", "l/it" };
	for (int i = 0; i < 3; i++) { char p[64]; mkdir(dirs[i], 0755); sprintf(p, "%s/LC_MESSAGES", dirs[i]); mkdir(p, 0755); }
	put("l/fr/LC_MESSAGES/t.mo", MO, sizeof MO);
	unsetenv("LANGUAGE"); unsetenv("LANG"); unsetenv("LC_ALL"); unsetenv("LC_MESSAGES");
	printf("domain at start: %s\n", textdomain(0));
	printf("unbound: %s %s\n", gettext("hello"), ngettext("%d file", "%d files", 2));
	char cwd[1024], abs[1100]; getcwd(cwd, sizeof cwd); sprintf(abs, "%s/l", cwd);
	{ int a = strcmp(bindtextdomain("t", abs), abs) == 0; int b = strcmp(bindtextdomain("t", 0), abs) == 0; printf("bind: %d %d\n", a, b); }
	{ const char *a = textdomain("t"), *b = textdomain(0); printf("domain: %s %s\n", a, b); }
	/* the C locale never translates */
	all("C");
	printf("set %d\n", setlocale(LC_ALL, "C.UTF-8") != 0);
	all("C.UTF-8");
	/* as a person's machine has it: the language is in the environment */
	setenv("LANG", "fr_FR.UTF-8", 1); printf("set %s\n", nul(setlocale(LC_ALL, "")));
	all("LANG=fr");
	setenv("LANG", "en_US.UTF-8", 1); setenv("LANGUAGE", "de_AT:fr", 1); printf("set %s\n", nul(setlocale(LC_ALL, "")));
	all("LANGUAGE=de_AT:fr");
	setenv("LANGUAGE", "", 1); setenv("LC_MESSAGES", "fr_FR.UTF-8", 1); { int ok = setlocale(LC_ALL, "") != 0; printf("set %d %s\n", ok, setlocale(LC_MESSAGES, 0)); }
	all("LC_MESSAGES=fr");
	unsetenv("LC_MESSAGES"); unsetenv("LANGUAGE"); setenv("LANG", "fr_FR.UTF-8", 1); setlocale(LC_ALL, "");
	printf("d: %s %s %s %s\n", dgettext("t", "hello"), dcgettext("t", "hello", LC_MESSAGES), dgettext("none", "hello"), dgettext(0, "hello"));
	printf("dn: %s %s %s\n", dngettext("t", "%d file", "%d files", 5), dcngettext("t", "%d file", "%d files", 2, LC_MESSAGES), dngettext("none", "x", "xs", 2));
	printf("other category: %s %s\n", dcgettext("t", "hello", LC_TIME), dcngettext("t", "%d file", "%d files", 1, LC_MONETARY));
	{ const char *m = "hello"; errno = EBADF; const char *a = gettext(m); printf("errno kept %d, same pointer again %d, untranslated is mine %d\n", errno == EBADF, a == gettext(m), gettext("absent") != 0); }
	{ const char *a = nul(bind_textdomain_codeset("t", 0)), *b = nul(bind_textdomain_codeset("t", "UTF-8")), *c = nul(bind_textdomain_codeset("t", 0)); printf("codeset: %s %s %s\n", a, b, c); }
	pthread_t t[4]; for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, thread, "bonjour");
	for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); printf("thread %d: %ld wrong\n", i, (long)r); }
	/* a second domain, and back to none */
	mkdir("u", 0755); mkdir("u/fr", 0755); mkdir("u/fr/LC_MESSAGES", 0755); put("u/fr/LC_MESSAGES/other.mo", MO, sizeof MO);
	bindtextdomain("other", "u"); textdomain("other"); printf("relative: %s\n", gettext("hello"));
	textdomain(""); { const char *a = textdomain(0), *b = gettext("hello"); printf("empty name: %s %s\n", a, b); }
	/* broken catalogues answer the message itself */
	bindtextdomain("bad", "u"); put("u/fr/LC_MESSAGES/bad.mo", "junkjunkjunkjunkjunkjunkjunk", 28); printf("junk: %s\n", dgettext("bad", "hello"));
	bindtextdomain("cut", "u"); put("u/fr/LC_MESSAGES/cut.mo", MO, 20); printf("cut: %s\n", dgettext("cut", "hello"));
	bindtextdomain("nil", "u"); put("u/fr/LC_MESSAGES/nil.mo", MO, 0); printf("nil: %s\n", dgettext("nil", "hello"));
	/* message catalogues */
	put("m.cat", CAT, sizeof CAT);
	nl_catd c = catopen("./m.cat", 0); printf("catopen %d\n", c != (nl_catd)-1);
	if (c != (nl_catd)-1) {
		printf("%s|%s|%s|%s|%s|\n", catgets(c, 1, 1, "d"), catgets(c, 1, 2, "d"), catgets(c, 1, 5, "d"), catgets(c, 3, 1, "d"), catgets(c, 3, 2, "d"));
		printf("%s|%s|%s|%s\n", catgets(c, 1, 3, "none"), catgets(c, 2, 1, "no set"), catgets(c, 1, 6, "past"), catgets(c, 9, 9, "far"));
		printf("close %d\n", catclose(c));
	}
	errno = 0; c = catopen("./absent.cat", 0); printf("absent %d %d\n", c == (nl_catd)-1, errno == ENOENT);
	printf("on the failed one: %s\n", catgets(c, 1, 1, "fallback"));
	setenv("NLSPATH", "./%N.cat", 1); c = catopen("m", 0); printf("NLSPATH %d %s\n", c != (nl_catd)-1, catgets(c, 1, 1, "d")); if (c != (nl_catd)-1) catclose(c);
	put("junk.cat", "junkjunkjunkjunkjunk", 20); errno = 0; c = catopen("./junk.cat", NL_CAT_LOCALE); printf("junk %d\n", c == (nl_catd)-1);
	return 0;
}
