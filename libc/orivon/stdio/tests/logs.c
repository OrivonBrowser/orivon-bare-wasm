// syslog and fmtmsg, as a program sees them on its own standard error.
// covers: f:openlog f:syslog f:vsyslog f:closelog f:setlogmask f:fmtmsg
// build: fork
// linux: no, a full Linux has a system log: what reaches standard error is written here by hand from syslog(3) and fmtmsg(3)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fmtmsg.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>
static void vs(int p, const char *f, ...) { va_list a; va_start(a, f); vsyslog(p, f, a); va_end(a); }
/* Standard error through a file, the process number in "[...]" replaced: the one thing that changes. */
static void drain(void) {
  fflush(stderr); FILE *e = fopen("lg", "r"); static char l[4000];
  char mine[32]; snprintf(mine, sizeof mine, "[%d]", (int)getpid());
  const char *prog = program_invocation_short_name; size_t pl = strlen(prog);
  while (e && fgets(l, sizeof l, e)) {
    const char *p = l; int nl = l[strlen(l) - 1] == '\n';
    if (!strncmp(p, prog, pl) && (p[pl] == ':' || p[pl] == '[')) { printf("PROG"); p += pl; }
    const char *m = strstr(p, mine);
    if (m) printf("%.*s[PID]%s", (int)(m - p), p, m + strlen(mine)); else fputs(p, stdout);
    if (!nl) putchar('\n');
  }
  if (e) fclose(e); if (!freopen("lg", "w", stderr)) exit(9);
}
int main(void) {
  if (!freopen("lg", "w", stderr)) return 1;
  syslog(LOG_ERR, "quiet: no LOG_PERROR"); puts("-- without openlog"); drain();
  openlog("tag", LOG_PERROR, LOG_USER); errno = ENOENT; syslog(LOG_ERR, "one %d %s", 1, "s"); printf("errno kept %d\n", errno == ENOENT);
  errno = EACCES; syslog(LOG_INFO, "because %m"); vs(LOG_WARNING, "v %d", 2); syslog(LOG_DEBUG, "newline already\n"); syslog(LOG_USER | LOG_NOTICE, "facility"); puts("-- tag"); drain();
  openlog("other", LOG_PERROR | LOG_PID, LOG_DAEMON); syslog(LOG_CRIT, "with pid"); puts("-- pid"); drain();
  int old = setlogmask(LOG_UPTO(LOG_WARNING)); printf("old mask %d\n", old); syslog(LOG_INFO, "masked"); syslog(LOG_ERR, "passes");
  printf("query %d\n", setlogmask(0) == LOG_UPTO(LOG_WARNING)); setlogmask(LOG_MASK(LOG_DEBUG)); syslog(LOG_ERR, "masked"); syslog(LOG_DEBUG, "only debug"); setlogmask(old); syslog(LOG_DEBUG, "all again"); puts("-- mask"); drain();
  closelog(); syslog(LOG_ERR, "after closelog"); closelog(); closelog(); puts("-- closed"); drain();
  openlog(NULL, LOG_PERROR, 0); syslog(LOG_ERR, "name of the program"); puts("-- null ident"); drain();
  openlog("big", LOG_PERROR, 0); syslog(LOG_ERR, "%01500d", 1); puts("-- long"); fflush(stderr); { FILE *e = fopen("lg", "r"); static char l[4000]; fgets(l, sizeof l, e); printf("%zu\n", strlen(l)); fclose(e); } if (!freopen("lg", "w", stderr)) return 9;
  printf("MM_OK %d\n", fmtmsg(MM_PRINT, "util:tool", MM_ERROR, "it broke", "mend it", "util:tool:001") == MM_OK); puts("-- fmtmsg full"); drain();
  printf("%d\n", fmtmsg(MM_PRINT, MM_NULLLBL, MM_WARNING, "only text", MM_NULLACT, MM_NULLTAG)); puts("-- text"); drain();
  printf("%d\n", fmtmsg(MM_PRINT, "a:b", MM_HALT, MM_NULLTXT, "act", MM_NULLTAG)); puts("-- halt"); drain();
  printf("%d\n", fmtmsg(MM_PRINT, "a:b", MM_INFO, "i", MM_NULLACT, "t:1")); printf("%d\n", fmtmsg(MM_PRINT, "a:b", MM_NOSEV, "n", MM_NULLACT, MM_NULLTAG)); puts("-- info"); drain();
  printf("bad label %d\n", fmtmsg(MM_PRINT, "nocolon", MM_ERROR, "x", MM_NULLACT, MM_NULLTAG) == MM_NOTOK); printf("long label %d\n", fmtmsg(MM_PRINT, "elevenchars:x", MM_ERROR, "x", MM_NULLACT, MM_NULLTAG) == MM_NOTOK); puts("-- bad"); drain();
  printf("nothing asked %d\n", fmtmsg(0, "a:b", MM_ERROR, "x", MM_NULLACT, MM_NULLTAG)); puts("-- nothing"); drain();
  remove("lg");
  return 0;
}
