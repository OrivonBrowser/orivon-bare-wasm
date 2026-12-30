// Names glibc has: the readers of numbers and times for a locale, roundeven, and the options and routing header of IPv6 (RFC 3542),
// built, read back, and refused where the arguments make no sense.
// covers: h:netinet/in.h h:stdlib.h h:wchar.h h:math.h
#include <arpa/inet.h>
#include <locale.h>
#include <math.h>
#include <netinet/in.h>
#include <netinet/ip6.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

static void show(const char *what, const unsigned char *b, int n) {
  printf("%s:", what);
  for (int i = 0; i < n; i++) printf(" %02x", b[i]);
  printf("\n");
}

int main(void) {
  locale_t c = newlocale(LC_ALL_MASK, "C", 0);
  char *end;
  wchar_t *wide;
  struct tm tm = {0};
  printf("%ld %lu %lld %llu\n", strtol_l("-12x", &end, 10, c), strtoul_l("ff", 0, 16, c), strtoll_l("-9000000000", 0, 0, c), strtoull_l("0777", 0, 0, c));
  printf("%s %ld %lu %lld %llu", end, wcstol_l(L"-7,", &wide, 10, c), wcstoul_l(L"z", 0, 36, c), wcstoll_l(L"0x10", 0, 0, c), wcstoull_l(L"5", 0, 10, c));
  printf(" %d %g %g %Lg\n", (int)*wide, wcstof_l(L"1.5", 0, c), wcstod_l(L"2.25", 0, c), wcstold_l(L"1e3", 0, c));
  end = strptime_l("3 Feb 2001 rest", "%d %b %Y", &tm, c);
  printf("%s %d %d %d %d\n", end, tm.tm_mday, tm.tm_mon, tm.tm_year, tm.tm_wday);
  for (double x = -2.5; x < 3; x += 0.5) printf("%g ", roundeven(x));
  printf("%g %g %g\n", roundeven(-0.0), (double)roundevenf(1e30f), (double)roundevenl(4.5L));

  unsigned char b[64], back[2 * sizeof(struct in6_addr) * 2 + 8];
  void *data;
  memset(b, 0xee, sizeof b);
  int at = inet6_opt_init(b, 40), ask = inet6_opt_init(0, 0);
  printf("init %d %d %d %d\n", at, ask, inet6_opt_init(b, 0), inet6_opt_init(b, 41));
  unsigned one = htonl(0x12345678);
  unsigned char small = 9;
  at = inet6_opt_append(b, 40, at, 5, 4, 4, &data);
  printf("value ends %d\n", inet6_opt_set_val(data, 0, &one, 4));
  int second = inet6_opt_append(b, 40, at, 0x22, 9, 8, &data);
  inet6_opt_set_val(data, 0, &small, 1);
  memset((char *)data + 1, 0x44, 8);
  int whole = inet6_opt_finish(b, 40, second);
  printf("append %d %d finish %d, asked %d %d\n", at, second, whole, inet6_opt_append(0, 0, 2, 5, 4, 4, 0), inet6_opt_finish(0, 0, 13));
  show("options", b, whole);
  printf("refused %d %d %d %d %d %d %d\n", inet6_opt_append(b, 40, 1, 5, 4, 4, &data), inet6_opt_append(b, 40, 2, 1, 4, 4, &data), inet6_opt_append(b, 40, 2, 5, 256, 4, &data),
    inet6_opt_append(b, 40, 2, 5, 4, 3, &data), inet6_opt_append(b, 40, 2, 5, 4, 8, &data), inet6_opt_append(b, 8, 2, 5, 8, 1, &data), inet6_opt_finish(b, 8, 9));
  uint8_t type;
  socklen_t length;
  for (int o = 0; (o = inet6_opt_next(b, whole, o, &type, &length, &data)) != -1;) {
    unsigned got = 0;
    inet6_opt_get_val(data, 0, &got, length < 4 ? length : 4);
    printf("next %d type %d length %d first %x\n", o, type, (int)length, (unsigned)ntohl(got));
  }
  printf("find %d", inet6_opt_find(b, whole, 0, 0x22, &length, &data));
  printf(" %d %d\n", (int)length, inet6_opt_find(b, whole, 0, 0x33, &length, &data));

  struct in6_addr a[3];
  char text[64];
  for (int i = 0; i < 3; i++) {
    snprintf(text, sizeof text, "2001:db8::%d", i + 1);
    inet_pton(AF_INET6, text, &a[i]);
  }
  printf("space %d %d %d %d\n", (int)inet6_rth_space(IPV6_RTHDR_TYPE_0, 3), (int)inet6_rth_space(IPV6_RTHDR_TYPE_0, 0), (int)inet6_rth_space(9, 1), (int)inet6_rth_space(IPV6_RTHDR_TYPE_0, 128));
  printf("too small %d\n", inet6_rth_init(back, 8, IPV6_RTHDR_TYPE_0, 1) != 0);
  inet6_rth_init(back, sizeof back, IPV6_RTHDR_TYPE_0, 3);
  for (int i = 0; i < 4; i++) printf("add %d ", inet6_rth_add(back, &a[i % 3]));
  printf("segments %d\n", inet6_rth_segments(back));
  show("routing", back, 8);
  printf("reverse %d:", inet6_rth_reverse(back, back));
  for (int i = 0; i < 3; i++) printf(" %s", inet_ntop(AF_INET6, inet6_rth_getaddr(back, i), text, sizeof text));
  printf(", past the end %d\n", inet6_rth_getaddr(back, 3) != 0);
  return 0;
}
