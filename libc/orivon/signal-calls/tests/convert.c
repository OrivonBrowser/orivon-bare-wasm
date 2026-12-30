// gmtime(3), timegm(3), mktime(3), asctime(3), ctime(3), difftime(3), strftime(3), strptime(3) from 1901 to 2100, in UTC and TZ rules.
// limit: 120
// covers: f:gmtime f:gmtime_r f:timegm f:mktime f:localtime f:localtime_r f:ctime f:ctime_r f:asctime f:asctime_r f:difftime f:strftime f:strftime_l f:strptime f:tzset
#include <limits.h>
#include <locale.h>
#include <time.h>
#include "t.h"

static unsigned long long hv;
static void mix(const void *p, size_t n) { const unsigned char *c = p; while (n--) { hv ^= *c++; hv *= 1099511628211ULL; } }
static void mixs(const char *s) { mix(s, strlen(s) + 1); }
static void mixtm(const struct tm *t) { int v[9] = {t->tm_sec, t->tm_min, t->tm_hour, t->tm_mday, t->tm_mon, t->tm_year, t->tm_wday, t->tm_yday, t->tm_isdst}; mix(v, sizeof v); long long o = t->tm_gmtoff; mix(&o, sizeof o); const char *z = t->tm_zone ? t->tm_zone : "(null)"; mixs(strcmp(z, "GMT") ? z : "UTC"); }
static const char *formats[] = {"%a|%A|%b|%B|%c", "%C|%d|%D|%e|%F", "%g|%G|%V|%h|%H|%I|%j", "%k|%l|%m|%M|%n|%p|%P", "%r|%R|%s|%S|%t|%T", "%u|%U|%w|%W|%x|%X", "%y|%Y|%z|%Z|%%", "%Ec|%EC|%Ex|%EX|%Ey|%EY", "%Od|%Oe|%OH|%OI|%Om|%OM|%OS|%Ou|%OU|%OV|%Ow|%OW|%Oy", "%-d|%_d|%0e|%^a|%^B|%#a|%#Z|%10Y|%-m|%04C"};
#define NF (int)(sizeof formats / sizeof *formats)
static void formatted(time_t t, const struct tm *tm) {
  char b[256];
  for (int i = 0; i < NF; i++) { size_t n = strftime(b, sizeof b, formats[i], tm); if (!n) b[0] = 0; unsigned long long nn = n; mix(&nn, sizeof nn); mixs(b); }
}
static void show(time_t t, const struct tm *tm) {
  char b[256];
  for (int i = 0; i < NF; i++) { if (!strftime(b, sizeof b, formats[i], tm)) b[0] = 0; SAY("  %d %s", i, b); }
}

static void walk(const char *zone, long long from, long long to, long long step, int print_every) {
  if (zone) setenv("TZ", zone, 1); else unsetenv("TZ");
  tzset();
  unsigned long long hg, hl, hm, hf, hc;
  SAY("zone %s: names %s %s offset %ld daylight %d", zone ? zone : "(none)", tzname[0], daylight ? tzname[1] : "-", timezone, !!daylight);
  hv = 14695981039346656037ULL; for (long long t = from; t <= to; t += step) { time_t x = t; struct tm a, *p; gmtime_r(&x, &a); p = gmtime(&x); mixtm(&a); mixtm(p); time_t back = timegm(&a); mix(&back, sizeof back); } hg = hv;
  hv = 14695981039346656037ULL; for (long long t = from; t <= to; t += step) { time_t x = t; struct tm a, *p; localtime_r(&x, &a); p = localtime(&x); mixtm(&a); mixtm(p); } hl = hv;
  hv = 14695981039346656037ULL; for (long long t = from; t <= to; t += step) { time_t x = t; struct tm a; localtime_r(&x, &a); time_t back = mktime(&a); mix(&back, sizeof back); mixtm(&a); a.tm_isdst = -1; back = mktime(&a); mix(&back, sizeof back); mixtm(&a); } hm = hv;
  hv = 14695981039346656037ULL; for (long long t = from; t <= to; t += step) { time_t x = t; struct tm a; localtime_r(&x, &a); formatted(x, &a); } hf = hv;
  hv = 14695981039346656037ULL; for (long long t = from; t <= to; t += step) { time_t x = t; char b[64]; struct tm a; mixs(ctime(&x)); mixs(ctime_r(&x, b)); localtime_r(&x, &a); mixs(asctime(&a)); mixs(asctime_r(&a, b)); } hc = hv;
  SAY("zone %s: gmtime %llx local %llx mktime %llx strftime %llx ctime %llx", zone ? zone : "(none)", hg, hl, hm, hf, hc);
  if (print_every) for (long long t = from; t <= to; t += step * print_every) { time_t x = t; struct tm a; localtime_r(&x, &a); char b[128]; strftime(b, sizeof b, "%F %T %z %Z w%w j%j", &a); SAY("  %lld %s dst %d", t, b, a.tm_isdst); }
}

int main(void) {
  long long from = -2177452800LL /* 1901 */, to = 4133980799LL /* 2100 */;
  setlocale(LC_ALL, "C");
  walk("UTC0", from, to, 86400 * 3 + 3607, 4001);
  walk("UTC0", -2147483648LL - 5, -2147483648LL + 5, 1, 0);
  walk("UTC0", 2147483640LL, 2147483660LL, 1, 0);
  walk("EST5EDT,M3.2.0,M11.1.0", 31536000 /* from 1971: glibc keeps no rules before */, to, 86400 + 3607, 4001);
  walk("CET-1CEST,M3.5.0,M10.5.0/3", 31536000 /* from 1971: glibc keeps no rules before */, to, 86400 + 3607, 4001);
  walk("NZST-12NZDT,M9.5.0,M4.1.0/3", 31536000 /* from 1971: glibc keeps no rules before */, to, 86400 * 2 + 1807, 4001);
  walk("<+0545>-5:45", from, to, 86400 * 30 + 11, 201);
  walk("<-03>3<-02>,M3.5.0/-2,M10.5.0/-1", 31536000 /* from 1971: glibc keeps no rules before */, to, 86400 * 2 + 3599, 3001);
  walk("IST-2IDT,M3.4.4/26,M10.5.0", 31536000 /* from 1971: glibc keeps no rules before */, to, 86400 * 2 + 3599, 3001);
  walk("XXX3:30YYY,J60/2,J300/2", 31536000 /* from 1971: glibc keeps no rules before */, to, 86400 * 2 + 3599, 3001);
  walk("AAA-1BBB,59,299", 31536000 /* from 1971: glibc keeps no rules before */, to, 86400 * 2 + 3599, 3001);
  walk("PST8PDT", 0, to, 86400 * 2 + 3599, 3001);
  walk("garbage!!", 0, 100000000, 86400 * 30, 10);
  walk("", 0, 100000000, 86400 * 30, 10);
  walk("GMT+0", 0, 100000000, 86400 * 30, 0);
  /* every second around a change of clocks */
  walk("CET-1CEST,M3.5.0,M10.5.0/3", 1711846800 - 4000, 1711846800 + 4000, 1, 0);
  walk("CET-1CEST,M3.5.0,M10.5.0/3", 1729990800 - 4000, 1729990800 + 4000, 1, 0);
  setenv("TZ", "UTC0", 1); tzset(); { time_t x = 981173106; struct tm a; gmtime_r(&x, &a); show(x, &a); }

  /* mktime normalizes, and answers both sides of a gap and an overlap */
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
  static const struct { int y, mo, d, h, mi, s, dst; } in[] = {
    {124,0,32,0,0,0,-1}, {124,12,1,0,0,0,-1}, {124,-1,1,0,0,0,-1}, {124,0,0,0,0,0,-1}, {124,1,29,25,61,61,-1}, {123,1,29,0,0,0,-1}, {70,0,1,0,0,-1,0}, {70,0,1,0,0,100000000,0}, {124,0,1000,0,0,0,0},
    {124,2,31,2,30,0,-1}, {124,2,31,2,30,0,0}, {124,2,31,2,30,0,1}, {124,9,27,2,30,0,-1}, {124,9,27,2,30,0,0}, {124,9,27,2,30,0,1}, {124,6,1,12,0,0,0}, {124,0,1,12,0,0,1}, {1,0,1,0,0,0,0}, {200,11,31,23,59,59,0}, {-2000,0,1,0,0,0,0}, {10000,0,1,0,0,0,0}};
  for (int i = 0; i < (int)(sizeof in / sizeof *in); i++) {
    struct tm a = {.tm_year = in[i].y, .tm_mon = in[i].mo, .tm_mday = in[i].d, .tm_hour = in[i].h, .tm_min = in[i].mi, .tm_sec = in[i].s, .tm_isdst = in[i].dst, .tm_wday = 99};
    struct tm g = a; errno = 0; time_t r = mktime(&a); int e = errno;
    SAY("mktime %d: %lld %s -> %d-%d-%d %d:%d:%d dst %d w %d j %d off %ld", i, (long long)r, r == -1 && a.tm_wday == 99 ? en(e) : "-", a.tm_year, a.tm_mon, a.tm_mday, a.tm_hour, a.tm_min, a.tm_sec, a.tm_isdst, a.tm_wday, a.tm_yday, a.tm_gmtoff);
    r = timegm(&g); SAY("timegm %d: %lld -> %d-%d-%d %d:%d:%d dst %d w %d j %d", i, (long long)r, g.tm_year, g.tm_mon, g.tm_mday, g.tm_hour, g.tm_min, g.tm_sec, g.tm_isdst, g.tm_wday, g.tm_yday);
  }
  { struct tm huge = {.tm_year = INT_MAX, .tm_mon = 11, .tm_mday = 31, .tm_wday = 99}; errno = 0; time_t r = mktime(&huge); SAY("year INT_MAX: fits %d", r != -1); }
  { time_t x = LLONG_MAX; errno = 0; struct tm *p = gmtime(&x); SAY("gmtime too far: null %d %s", !p, en(errno)); errno = 0; p = localtime(&x); SAY("localtime too far: null %d %s", !p, en(errno));
    struct tm a; errno = 0; SAY("gmtime_r too far null %d %s", !gmtime_r(&x, &a), en(errno)); char b[64]; errno = 0; SAY("ctime_r too far null %d", !ctime_r(&x, b)); }
  SAY("difftime %.1f %.1f %.1f", difftime(10, 3), difftime(3, 10), difftime((time_t)4000000000LL, (time_t)-4000000000LL));
  { char b[64] = "zz"; struct tm a; time_t x = 0; gmtime_r(&x, &a);
    SAY("strftime too small %zu", strftime(b, 4, "%Y", &a)); SAY("strftime just fits %zu %s", strftime(b, 5, "%Y", &a), b); SAY("strftime empty %zu", strftime(b, sizeof b, "", &a)); SAY("strftime size 0 %zu", strftime(b, 0, "%Y", &a)); SAY("unknown %zu %s", strftime(b, sizeof b, "%Q|%", &a), b);
    locale_t l = newlocale(LC_ALL_MASK, "C", (locale_t)0); SAY("strftime_l %zu %s", strftime_l(b, sizeof b, "%a %b %p %c", &a, l), b); freelocale(l); }

  /* strptime reads back what strftime writes */
  setenv("TZ", "UTC0", 1); tzset();
  static const char *pf[] = {"%Y-%m-%d %H:%M:%S", "%d/%b/%Y %I:%M:%S %p", "%A, %B %d %Y", "%Y %j", "%y-%m-%d", "%C%y%m%d", "%D %R", "%T %F", "%c", "%x %X", "%r", "%e %h %Y", "%n%Y%t%m", "%s", "%Y %U %a", "%Y %W %w", "%G-W%V-%u", "%z %Y", "%Z %Y", "%Ey %Od %Y"};
  for (int i = 0; i < (int)(sizeof pf / sizeof *pf); i++) {
    hv = 14695981039346656037ULL; int fails = 0;
    for (long long t = -2000000000LL; t <= 4000000000LL; t += 86400LL * 17 + 3671) {
      time_t x = t; struct tm a, b; char s[128]; gmtime_r(&x, &a); strftime(s, sizeof s, pf[i], &a); memset(&b, 0, sizeof b); b.tm_mday = 1; char *end = strptime(s, pf[i], &b);
      if (!end) { fails++; continue; }
      int v[8] = {b.tm_sec, b.tm_min, b.tm_hour, b.tm_mday, b.tm_mon, b.tm_year, b.tm_wday, b.tm_yday}; mix(v, sizeof v); mixs(end); long long o = b.tm_gmtoff; mix(&o, sizeof o);
    }
    time_t x = 981173106; struct tm a, b; char s[128]; gmtime_r(&x, &a); strftime(s, sizeof s, pf[i], &a); memset(&b, 0, sizeof b); char *end = strptime(s, pf[i], &b);
    SAY("strptime %s: [%s] rest %s -> %d-%d-%d %d:%d:%d w %d j %d off %ld; all %llx failed %d", pf[i], s, end ? (*end ? end : "none") : "NULL", b.tm_year, b.tm_mon, b.tm_mday, b.tm_hour, b.tm_min, b.tm_sec, b.tm_wday, b.tm_yday, b.tm_gmtoff, hv, fails);
  }
  static const struct { const char *s, *f; } bad[] = {{"13", "%m"}, {"0", "%m"}, {"32", "%d"}, {"24", "%H"}, {"60", "%M"}, {"61", "%S"}, {"62", "%S"}, {"367", "%j"}, {"Foo", "%a"}, {"abc", "%Y"}, {"", "%Y"}, {"2024x", "%Y"}, {"  7", "%d"}, {"7", "  %d"}, {"jAnUaRy", "%b"}, {"Jan", "%B"}, {"sun", "%A"}, {"pm 3", "%p %I"}, {"3 PM", "%I %p"}, {"12 am", "%I %p"}, {"+0130", "%z"}, {"-08:00", "%z"}, {"Z", "%z"}, {"+1", "%z"}, {"%", "%%"}, {"x", "y"}, {"2024-02-30", "%F"}, {"1234567890123", "%s"}, {"-5", "%Y"}};
  for (int i = 0; i < (int)(sizeof bad / sizeof *bad); i++) {
    struct tm b; memset(&b, 0, sizeof b); char *end = strptime(bad[i].s, bad[i].f, &b);
    SAY("strptime '%s' '%s': %d rest %s -> %d %d %d %d %d %d off %ld", bad[i].s, bad[i].f, !!end, end ? end : "-", end ? b.tm_year : 0, end ? b.tm_mon : 0, end ? b.tm_mday : 0, end ? b.tm_hour : 0, end ? b.tm_min : 0, end ? b.tm_sec : 0, end ? b.tm_gmtoff : 0);
  }
  return 0;
}
