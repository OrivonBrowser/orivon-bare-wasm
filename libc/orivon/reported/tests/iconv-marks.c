// covers: f:iconv f:iconv_open f:iconv_close h:iconv.h
// UTF-16 and UTF-32 with no byte order in their name: written little-endian after one mark for each text, read by their mark or little-endian without one.
// UCS-2 and UCS-4 have no mark.
#include <errno.h>
#include <iconv.h>
#include <stdio.h>
#include <string.h>

static void bytes(const char *from, const char *to) { for (; from < to; from++) printf(" %02x", (unsigned char)*from); }
static const char *why(size_t r) { return r != (size_t)-1 ? "ok" : errno == E2BIG ? "E2BIG" : errno == EINVAL ? "EINVAL" : errno == EILSEQ ? "EILSEQ" : "other"; }

/* The text, the same again in the same conversion, and once more after a reset. */
static void go(const char *to, const char *from, const char *text, size_t length) {
  iconv_t cd = iconv_open(to, from);
  printf("%s from %s:", to, from);
  if (cd == (iconv_t)-1) { printf(" %s\n", why(-1)); return; }
  char out[128], *p = out;
  size_t room = sizeof out;
  for (int turn = 0; turn < 3; turn++) {
    char *in = (char *)text, *begun = p;
    size_t left = length;
    if (turn == 2) { size_t r = iconv(cd, 0, 0, &p, &room); printf(" reset %s", why(r)); bytes(begun, p); begun = p; }
    size_t r = iconv(cd, &in, &left, &p, &room);
    bytes(begun, p);
    printf(" %s %d%s", why(r), (int)left, turn < 2 ? " |" : "\n");
  }
  if (iconv_close(cd) != 0) puts("not closed");
}

int main(void) {
  const char *names[] = { "UTF-16", "utf16", "UTF-32", "UNICODE", "UCS-2", "UCS-4", "ISO-10646/UCS2/", "ISO-10646/UCS4/", "UTF-16LE", "UTF-16BE", "UTF-32LE", "UTF-32BE", "UTF-16//TRANSLIT", "UTF-16//IGNORE", "UTF-8" };
  for (int i = 0; i < sizeof names / sizeof *names; i++) go(names[i], "UTF-8", "A\xc3\xa9\xf0\x9f\x98\x80", 3);
  go("UTF-16", "UTF-8", "\xf0\x9f\x98\x80", 4);
  go("UTF-32", "UTF-8", "\xf0\x9f\x98\x80", 4);
  go("UTF-16", "ISO-8859-1", "\xe9", 1);
  go("UTF-8", "UTF-16", "\xff\xfe" "A\0", 4);
  go("UTF-8", "UTF-16", "\xfe\xff\0A", 4);
  go("UTF-8", "UTF-16", "A\0", 2);
  go("UTF-8", "UTF-32", "\xff\xfe\0\0A\0\0\0", 8);
  go("UTF-8", "UTF-32", "\0\0\xfe\xff\0\0\0A", 8);
  go("UTF-8", "UTF-32", "A\0\0\0", 4);
  go("UTF-8", "UTF-16LE", "\xff\xfe" "A\0", 4);
  go("UTF-8", "UCS-2", "A\0", 2);
  go("UTF-8", "UCS-4", "\0\0\0A", 4);
  go("UTF-16", "UTF-16", "\xfe\xff\0A", 4);
  go("UTF-16LE", "UTF-16", "\xfe\xff\0A", 4);
  go("UTF-16", "UTF-16LE", "A\0", 2);

  /* A mark that does not fit is not lost. */
  iconv_t cd = iconv_open("UTF-16", "UTF-8");
  char out[8], *p = out, *in = "A";
  size_t left = 1, room = 1;
  size_t r = iconv(cd, &in, &left, &p, &room);
  printf("room for 1: %s, %d left, %d written\n", why(r), (int)left, (int)(p - out));
  room = 3;
  r = iconv(cd, &in, &left, &p, &room);
  printf("room for 3: %s, %d left,", why(r), (int)left); bytes(out, p);
  room = 2;
  r = iconv(cd, &in, &left, &p, &room);
  printf("\nroom for 2 more: %s, %d left,", why(r), (int)left); bytes(out, p);
  puts("");
  if (iconv_close(cd) != 0) puts("not closed");
  return 0;
}
