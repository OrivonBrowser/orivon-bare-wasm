// What a name may be: length, bytes, case, slashes, dots, links that lead round, and whole paths up to PATH_MAX.
// limit: 150
// covers: f:open f:mkdir f:rmdir f:unlink f:symlink f:readlink f:realpath f:stat f:lstat f:link f:rename
#include "t.h"
#include <limits.h>

static char deep[9000];

int main(void) {
  // Below the root: "." and relative answers mean what they do anywhere.
  mkdir("top", 0755);
  chdir("top");
  char name[300], b[5000];
  struct stat s;
  int fd;
  memset(name, 'n', 255); name[255] = 0;
  CKFD("name of 255", fd, open(name, O_WRONLY | O_CREAT, 0644));
  close(fd);
  CK("stat 255", stat(name, &s));
  static char other[300];
  memcpy(other, name, sizeof other);
  other[0] = 'm';
  CK("rename 255 to 255", rename(name, other));
  CK("and back", rename(other, name));
  CK("unlink 255", unlink(name));
  memset(name, 'n', 256); name[256] = 0;
  CKFD("name of 256", fd, open(name, O_WRONLY | O_CREAT, 0644));
  CK("mkdir 256", mkdir(name, 0755));
  CK("stat 256", stat(name, &s));
  CK("unlink 256", unlink(name));
  CK("symlink name 256", symlink("x", name));
  put("short", "s");
  CK("rename to 256", rename("short", name));
  CK("link to 256", link("short", name));
  snprintf(b, sizeof b, "%s/x", name);
  CK("256 in the middle", stat(b, &s));
  // 85 three-byte characters are 255 bytes; one more byte is one too many.
  name[0] = 0;
  for (int i = 0; i < 85; i++) strcat(name, "\xe2\x82\xac");
  CKFD("255 bytes of UTF-8", fd, open(name, O_WRONLY | O_CREAT, 0644));
  close(fd);
  CK("unlink it", unlink(name));
  strcat(name, "a");
  CKFD("256 bytes of UTF-8", fd, open(name, O_WRONLY | O_CREAT, 0644));
  const char *odd[] = {"with space", "tab\there", "line\nbreak", "back\\slash", "colon:name", "star*?", "quote\"'", "<>|",
                       "trail.", "trail ", "...", "..x", "-dash", "CON", "nul", "aux.txt", "%41", "#hash", "~tilde", "\x01\x7f",
                       "\xc3\xa9", "e\xcc\x81", "\xf0\x9f\x98\x80", "a\xffz", "\x80", "\xc3", "\xed\xa0\x80", "\xc0\xaf"};
  mkdir("odd", 0755);
  CK("chdir odd", chdir("odd"));
  for (unsigned i = 0; i < sizeof odd / sizeof *odd; i++) {
    put(odd[i], "v");
    int ok = !strcmp(slurp(odd[i]), "v") && !stat(odd[i], &s);
    printf("odd %u kept %d\n", i, ok);
  }
  CK("unlink the bad-byte one", unlink("a\xffz"));
  CKFD("it is gone", fd, open("a\xffz", O_RDONLY));
  // Case is told apart.
  put("Name", "upper");
  put("name", "lower");
  put("NAME", "all");
  printf("%s ", slurp("Name"));
  printf("%s ", slurp("name"));
  printf("%s\n", slurp("NAME"));
  CKFD("nAME is not there", fd, open("nAME", O_RDONLY));
  CK("rename by case", rename("name", "NaMe"));
  CKFD("old case gone", fd, open("name", O_RDONLY));
  printf("%s\n", slurp("NaMe"));
  CK("chdir back", chdir(".."));
  // Slashes.
  put("f", "f");
  mkdir("d", 0755);
  CK("file/", stat("f/", &s));
  CKFD("open file/", fd, open("f/", O_RDONLY));
  CKFD("creat new/", fd, open("new/", O_WRONLY | O_CREAT, 0644));
  CK("unlink file/", unlink("f/"));
  CK("unlink dir", unlink("d"));
  CK("unlink dir/", unlink("d/"));
  CK("rmdir file", rmdir("f"));
  CK("rmdir file/", rmdir("f/"));
  CK("stat dir/", stat("d/", &s));
  CK("stat dir//", stat("d////", &s));
  CK("stat //d", stat(".//d//.", &s));
  CK("mkdir new/", mkdir("m/", 0755));
  CK("rmdir m/", rmdir("m/"));
  CK("rename file to new/", rename("f", "g/"));
  CK("rename file/ to new", rename("f/", "g"));
  CK("rename dir/ to new/", rename("d/", "e/"));
  CK("rename back", rename("e", "d"));
  CK("symlink new/", symlink("x", "sl/"));
  CK("link new/", link("f", "g/"));
  CK("empty path stat", stat("", &s));
  CK("empty path mkdir", mkdir("", 0755));
  CK("empty path unlink", unlink(""));
  // Dots.
  CK("stat /..", stat("/..", &s)); printf("  dir %d\n", S_ISDIR(s.st_mode));
  CK("stat /../../..", stat("/../../../..", &s));
  struct stat r;
  stat("/", &r);
  stat("/../..", &s);
  printf("root above root is root %d\n", r.st_ino == s.st_ino);
  CK("stat missing/..", stat("none/..", &s));
  CK("stat file/..", stat("f/..", &s));
  CK("stat file/.", stat("f/.", &s));
  CK("mkdir .", mkdir(".", 0755));
  CK("mkdir ..", mkdir("..", 0755));
  CK("mkdir /", mkdir("/", 0755));
  CK("rmdir /", rmdir("/"));
  CK("rmdir .", rmdir("."));
  CK("rmdir d/..", rmdir("d/.."));
  CK("rmdir d/.", rmdir("d/."));
  CK("unlink .", unlink("."));
  CK("rename d/.. ", rename("d/..", "q"));
  CKFD("open .", fd, open(".", O_RDONLY));
  close(fd);
  // Links round in circles.
  symlink("self", "self");
  symlink("two", "one");
  symlink("one", "two");
  CK("stat self", stat("self", &s));
  CK("lstat self", lstat("self", &s));
  CK("stat ring", stat("one", &s));
  CK("stat through ring", stat("one/x", &s));
  CKFD("open ring", fd, open("one", O_RDONLY));
  CK("realpath ring", realpath("one", b) ? 0 : -1);
  CK("unlink ring", unlink("one"));
  // A chain of 40 links is followed, 41 is not.
  put("end", "E");
  char from[32], to[32];
  strcpy(to, "end");
  int good = 0;
  for (int i = 1; i <= 45; i++) {
    snprintf(from, sizeof from, "c%d", i);
    symlink(to, from);
    strcpy(to, from);
    if (!stat(from, &s)) good = i;
  }
  printf("longest chain followed %d\n", good);
  CK("stat one past", stat("c41", &s));
  // Long targets.
  memset(b, 't', 4095); b[4095] = 0;
  CK("symlink 4095", symlink(b, "long"));
  static char got[8192];
  CK("readlink it", readlink("long", got, sizeof got));
  CK("readlink short buffer", readlink("long", got, 10)); printf("  %.10s\n", got);
  CK("readlink size 0", readlink("long", got, 0));
  CK("readlink a file", readlink("f", got, 10));
  CK("readlink missing", readlink("none", got, 10));
  memset(b, 't', 4096); b[4096] = 0;
  CK("symlink 4096", symlink(b, "longer"));
  CK("symlink empty target", symlink("", "nil"));
  // Paths: 4095 bytes and a NUL fit, 4096 do not.
  memset(deep, 0, sizeof deep);
  for (int i = 0; i < 2047; i++) strcat(deep, "./");
  strcat(deep, "f"); // 4095 bytes
  printf("path length %zu\n", strlen(deep));
  strcat(deep, "x"); // 4096
  CK("stat 4096", stat(deep, &s));
  CKFD("open 4096", fd, open(deep, O_RDONLY));
  CK("mkdir 4096", mkdir(deep, 0755));
  CK("unlink 4096", unlink(deep));
  CK("rename 4096", rename(deep, "q"));
  return 0;
}
