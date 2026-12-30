// rename, renameat and renameat2 over files, folders, links, open files and into themselves; unlink and remove.
// covers: f:rename f:renameat f:renameat2 f:remove f:unlink f:unlinkat f:rmdir f:mkdir f:mkdirat
#include "t.h"

static const char *kind(const char *p) {
  struct stat s;
  if (lstat(p, &s)) return "gone";
  return S_ISDIR(s.st_mode) ? "dir" : S_ISLNK(s.st_mode) ? "link" : S_ISFIFO(s.st_mode) ? "fifo" : "file";
}

int main(void) {
  char b[16] = {0};
  put("a", "A"); put("b", "B");
  int oa = open("a", O_RDONLY), ob = open("b", O_RDWR);
  CK("over an open file", rename("a", "b"));
  printf("a %s, b %s\n", kind("a"), slurp("b"));
  CK("old target still reads", read(ob, b, 1)); printf("  %c\n", b[0]);
  CK("and writes", write(ob, "more", 4));
  struct stat s, t;
  fstat(ob, &s); printf("  old links %d size %lld\n", (int)s.st_nlink, (long long)s.st_size);
  printf("  b unchanged %s\n", slurp("b"));
  CK("moved source still reads", read(oa, b, 1)); printf("  %c\n", b[0]);
  fstat(oa, &s); stat("b", &t); printf("  same file %d\n", s.st_ino == t.st_ino);
  close(oa); close(ob);
  // An open file that is renamed keeps writing to the new name.
  int fd = open("b", O_WRONLY | O_APPEND);
  CK("rename while writing", rename("b", "c"));
  write(fd, "+", 1);
  printf("c %s b %s\n", slurp("c"), kind("b"));
  close(fd);
  CK("onto itself", rename("c", "c"));
  CK("by another spelling", rename("c", "./c"));
  printf("c %s\n", slurp("c"));
  link("c", "c2");
  CK("onto its other name", rename("c", "c2"));
  printf("both stay %s %s\n", kind("c"), kind("c2"));
  CK("unlink c2", unlink("c2"));
  CK("missing source", rename("none", "x"));
  CK("missing target folder", rename("c", "no/x"));
  CK("source through a file", rename("c/x", "y"));
  CK("target through a file", rename("c", "c/x"));
  mkdir("d", 0755); mkdir("e", 0755); put("d/in", "I");
  CK("file onto folder", rename("c", "e"));
  CK("folder onto file", rename("e", "c"));
  CK("folder into itself", rename("d", "d/sub"));
  mkdir("d/k", 0755);
  CK("folder into its child", rename("d", "d/k/sub"));
  CK("parent over child", rename("d/k", "d"));
  CK("folder onto empty folder", rename("d", "e"));
  printf("d %s e/in %s\n", kind("d"), slurp("e/in"));
  mkdir("d", 0755); put("d/x", "x");
  CK("folder onto full folder", rename("d", "e"));
  CK("folder onto itself", rename("e", "e"));
  // An open folder and a current folder move with it.
  int dir = open("e", O_RDONLY | O_DIRECTORY);
  CK("chdir", chdir("e"));
  CK("rename the current folder", rename("../e", "../f"));
  printf("relative still works %s\n", slurp("in"));
  char cwd[4096];
  getcwd(cwd, sizeof cwd);
  printf("cwd ends /f %d\n", strlen(cwd) >= 2 && !strcmp(cwd + strlen(cwd) - 2, "/f"));
  put("made", "m");
  printf("made %s\n", slurp("../f/made"));
  chdir("..");
  CKFD("openat after", fd, openat(dir, "in", O_RDONLY));
  close(fd); close(dir);
  // Links are moved, not followed.
  symlink("c", "l");
  CK("rename a link", rename("l", "l2"));
  printf("l2 %s c %s\n", kind("l2"), kind("c"));
  CK("over a link", rename("c", "l2"));
  printf("l2 %s c %s ", kind("l2"), kind("c"));
  printf("%s\n", slurp("l2"));
  symlink("f", "lf");
  CK("folder onto a link to a folder", rename("d", "lf"));
  CK("link to folder moves alone", rename("lf", "lg"));
  printf("f %s lg %s\n", kind("f"), kind("lg"));
  CK("rename link/ to x", rename("lg/", "x"));
  printf("then f %s lg %s x %s\n", kind("f"), kind("lg"), kind("x"));
  // A link to a folder, written with a slash, is no folder to move or remove.
  mkdir("kept", 0755); symlink("kept", "lk");
  CK("rmdir link/", rmdir("lk/"));
  CK("unlink link/", unlink("lk/"));
  CK("rename onto link/", rename("kept", "lk/"));
  printf("kept %s lk %s\n", kind("kept"), kind("lk"));
  // At forms.
  mkdir("from", 0755); mkdir("to", 0755); put("from/n", "N");
  int a = open("from", O_PATH), z = open("to", O_RDONLY);
  CK("renameat", renameat(a, "n", z, "m"));
  printf("%s %s\n", kind("from/n"), slurp("to/m"));
  CK("renameat bad fd", renameat(99, "m", z, "m"));
  CK("renameat file fd", renameat(open("to/m", O_RDONLY), "m", z, "q"));
  CK("renameat AT_FDCWD", renameat(AT_FDCWD, "to/m", AT_FDCWD, "to/n"));
  CK("renameat2 0", renameat2(AT_FDCWD, "to/n", AT_FDCWD, "to/o", 0));
  put("one", "1"); put("two", "2");
  CK("NOREPLACE onto a file", renameat2(AT_FDCWD, "one", AT_FDCWD, "two", RENAME_NOREPLACE));
  CK("NOREPLACE onto a dangling link", (symlink("nothing", "dang"), renameat2(AT_FDCWD, "one", AT_FDCWD, "dang", RENAME_NOREPLACE)));
  CK("NOREPLACE onto itself", renameat2(AT_FDCWD, "one", AT_FDCWD, "one", RENAME_NOREPLACE));
  CK("NOREPLACE fresh", renameat2(AT_FDCWD, "one", AT_FDCWD, "three", RENAME_NOREPLACE));
  printf("%s ", kind("one"));
  printf("%s ", slurp("two"));
  printf("%s\n", slurp("three"));
  CK("EXCHANGE files", renameat2(AT_FDCWD, "two", AT_FDCWD, "three", RENAME_EXCHANGE));
  printf("%s ", slurp("two"));
  printf("%s\n", slurp("three"));
  CK("EXCHANGE file and folder", renameat2(AT_FDCWD, "two", AT_FDCWD, "f", RENAME_EXCHANGE));
  printf("two %s f %s %s\n", kind("two"), kind("f"), slurp("two/made"));
  CK("EXCHANGE back", renameat2(AT_FDCWD, "two", AT_FDCWD, "f", RENAME_EXCHANGE));
  CK("EXCHANGE missing", renameat2(AT_FDCWD, "two", AT_FDCWD, "none", RENAME_EXCHANGE));
  CK("EXCHANGE missing source", renameat2(AT_FDCWD, "none", AT_FDCWD, "two", RENAME_EXCHANGE));
  CK("EXCHANGE folder with child", renameat2(AT_FDCWD, "d", AT_FDCWD, "d/x", RENAME_EXCHANGE));
  CK("EXCHANGE|NOREPLACE", renameat2(AT_FDCWD, "two", AT_FDCWD, "three", RENAME_EXCHANGE | RENAME_NOREPLACE));
  CK("bad flag", renameat2(AT_FDCWD, "two", AT_FDCWD, "three", 1 << 10));
  // unlink, rmdir, remove, unlinkat, mkdirat.
  put("u", "gone");
  fd = open("u", O_RDWR);
  CK("unlink open", unlink("u"));
  printf("u %s\n", kind("u"));
  memset(b, 0, sizeof b);
  CK("read it", read(fd, b, 10)); printf("  %s\n", b);
  CK("write it", write(fd, "!", 1));
  CK("seek it", lseek(fd, 0, SEEK_END));
  CK("cut it", ftruncate(fd, 2));
  fstat(fd, &s); printf("  links %d size %lld\n", (int)s.st_nlink, (long long)s.st_size);
  put("u", "new");
  memset(b, 0, sizeof b);
  CK("old one is its own", pread(fd, b, 10, 0)); printf("  %s / %s\n", b, slurp("u"));
  close(fd);
  CK("unlink u", unlink("u"));
  CK("unlink again", unlink("u"));
  CK("remove a file", (put("r", "r"), remove("r")));
  CK("remove a folder", (mkdir("r", 0755), remove("r")));
  CK("remove a full folder", remove("e") ? -1 : 0);
  CK("remove a full folder d", remove("d"));
  CK("remove missing", remove("r"));
  CK("rmdir full", rmdir("d"));
  CK("rmdir missing", rmdir("none"));
  CK("rmdir a link", rmdir("lg"));
  CK("unlink a link to folder", unlink("lg"));
  printf("f still %s\n", kind("f"));
  CK("mkdirat", mkdirat(z, "sub", 0755));
  printf("%s\n", kind("to/sub"));
  CK("mkdirat again", mkdirat(z, "sub", 0755));
  CK("mkdirat bad", mkdirat(99, "sub", 0755));
  CK("mkdirat AT_FDCWD", mkdirat(AT_FDCWD, "made-here", 0755));
  CK("mkdir over file", mkdir("two", 0755));
  CK("mkdir over link", mkdir("dang", 0755));
  CK("mkdir missing parent", mkdir("no/no", 0755));
  CK("unlinkat dir without flag", unlinkat(z, "sub", 0));
  CK("unlinkat REMOVEDIR", unlinkat(z, "sub", AT_REMOVEDIR));
  CK("unlinkat file with REMOVEDIR", unlinkat(z, "o", AT_REMOVEDIR));
  CK("unlinkat file", unlinkat(z, "o", 0));
  CK("unlinkat bad flag", unlinkat(z, "o", 0x4000));
  CK("unlinkat bad fd", unlinkat(99, "o", 0));
  return 0;
}
