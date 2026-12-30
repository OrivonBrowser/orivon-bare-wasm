// The calls that take a path, each from a folder's descriptor: the ordinary use, each errno, names at their limits.
// linux: no, calls the WASI and WASIX imports by hand; each errno is the one POSIX names for the same call
// covers: w:path_create_directory w:path_rename w:path_unlink_file w:path_open w:path_open2 w:path_filestat_get
// covers: w:path_filestat_set_times w:fd_readdir w:path_link w:path_readlink w:path_symlink w:path_remove_directory
#include "w.h"
#include <fcntl.h>
#include <sys/stat.h>

static int d;  // the folder every relative path below starts from
static __wasi_filestat_t s; static uint32_t n;
#define L(x) P(x), (int32_t)strlen(x)
#define RW (__WASI_RIGHTS_FD_READ | __WASI_RIGHTS_FD_WRITE | __WASI_RIGHTS_FD_SEEK | __WASI_RIGHTS_FD_FILESTAT_GET)

static int wopen (const char *p, int lookup, int oflags, uint64_t rights, int flags, uint32_t *fd) { return w_path_open(d, lookup, L(p), oflags, rights, rights, flags, P(fd)); }
static int stat_ (const char *p, int lookup) { memset(&s, 0xee, sizeof s); return w_path_filestat_get(d, lookup, L(p), P(&s)); }
static int mk (const char *p) { return w_path_create_directory(d, L(p)); }
static int rm (const char *p) { return w_path_remove_directory(d, L(p)); }
static int un (const char *p) { return w_path_unlink_file(d, L(p)); }
static int ren (const char *a, const char *b) { return w_path_rename(d, L(a), d, L(b)); }
static int sym (const char *t, const char *p) { return w_path_symlink(L(t), d, L(p)); }
static int ln (const char *a, int lookup, const char *b) { return w_path_link(d, lookup, L(a), d, L(b)); }
static int rl (const char *p, char *buf, int len) { return w_path_readlink(d, L(p), P(buf), len, P(&n)); }
static void make (const char *p, const char *text) { uint32_t fd; CHK("make", wopen(p, 0, __WASI_OFLAGS_CREAT | __WASI_OFLAGS_TRUNC, RW, 0, &fd), 0); w_fd_write(fd, P(cv(text, strlen(text))), 1, P(&n)); w_fd_close(fd); }

static void folders (void) {
  CHK("mkdir", mk("a"), 0); CHK("mkdir again", mk("a"), ERR(EXIST)); CHK("mkdir with slash", mk("b/"), 0);
  CHK("mkdir nested", mk("a/b"), 0); CHK("mkdir no parent", mk("no/x"), ERR(NOENT)); CHK("mkdir empty", mk(""), ERR(NOENT));
  CHK("mkdir dot", mk("."), ERR(EXIST));
  make("f", "hello");
  CHK("mkdir under a file", mk("f/x"), ERR(NOTDIR)); CHK("mkdir a file's name", mk("f"), ERR(EXIST));
  char big[300]; memset(big, 'n', 299); big[299] = 0; CHK("mkdir name of 299", mk(big), ERR(NAMETOOLONG));
  big[255] = 0; CHK("mkdir name of 255", mk(big), 0); CHK("rmdir name of 255", rm(big), 0);
  big[255] = 'n'; big[256] = 0; CHK("mkdir name of 256", mk(big), ERR(NAMETOOLONG));
  CHK("mkdir closed dirfd", w_path_create_directory(200, L("z")), ERR(BADF));
  CHK("mkdir from a file", w_path_create_directory(open("f", O_RDONLY), L("z")), ERR(NOTDIR));
  CHKF("mkdir path past end", w_path_create_directory(d, BADP, 4));
  CHKF("mkdir path straddles", w_path_create_directory(d, BADP - 1, 4));
  { int e = w_path_create_directory(d, P(big), -1); CHKT("mkdir length 2^32-1", e == ERR(NAMETOOLONG) || e == ERR(FAULT) || e == 78); }
  CHK("rmdir not empty", rm("a"), ERR(NOTEMPTY)); CHK("rmdir a file", rm("f"), ERR(NOTDIR)); CHK("rmdir missing", rm("no"), ERR(NOENT));
  CHK("rmdir dot", rm("a/."), ERR(INVAL)); CHK("rmdir dotdot", rm("a/b/.."), ERR(NOTEMPTY));
  CHK("rmdir empty name", rm(""), ERR(NOENT)); CHK("rmdir", rm("a/b"), 0); CHK("rmdir gone", stat_("a/b", 0), ERR(NOENT));
  CHK("rmdir with slash", rm("b/"), 0); CHKF("rmdir past end", w_path_remove_directory(d, BADP, 4));
  CHK("rmdir closed dirfd", w_path_remove_directory(200, L("a")), ERR(BADF));
}

static void files (void) {
  uint32_t fd, fd2;
  CHK("open missing", wopen("no", 0, 0, RW, 0, &fd), ERR(NOENT));
  CHK("open excl new", wopen("e", 0, __WASI_OFLAGS_CREAT | __WASI_OFLAGS_EXCL, RW, 0, &fd), 0); w_fd_close(fd);
  CHK("open excl again", wopen("e", 0, __WASI_OFLAGS_CREAT | __WASI_OFLAGS_EXCL, RW, 0, &fd), ERR(EXIST));
  CHK("open excl a folder", wopen("a", 0, __WASI_OFLAGS_CREAT | __WASI_OFLAGS_EXCL, RW, 0, &fd), ERR(EXIST));
  CHK("open trunc", wopen("f", 0, __WASI_OFLAGS_TRUNC, RW, 0, &fd), 0); w_fd_filestat_get(fd, P(&s)); CHK("truncated", s.size, 0); w_fd_close(fd);
  make("f", "hello");
  CHK("open a file as folder", wopen("f", 0, __WASI_OFLAGS_DIRECTORY, RW, 0, &fd), ERR(NOTDIR));
  CHK("open folder for writing", wopen("a", 0, 0, RW, 0, &fd), ERR(ISDIR));
  CHK("open folder", wopen("a", 0, __WASI_OFLAGS_DIRECTORY, __WASI_RIGHTS_FD_READDIR, 0, &fd), 0); w_fd_close(fd);
  CHK("open file with slash", wopen("f/", 0, 0, RW, 0, &fd), ERR(NOTDIR));
  CHK("open under file", wopen("f/x", 0, 0, RW, 0, &fd), ERR(NOTDIR));
  CHK("open empty", wopen("", 0, 0, RW, 0, &fd), ERR(NOENT));
  CHK("open append", wopen("f", 0, 0, RW, __WASI_FDFLAGS_APPEND, &fd), 0); w_fd_write(fd, P(cv("!", 1)), 1, P(&n)); w_fd_filestat_get(fd, P(&s)); CHK("appended", s.size, 6); w_fd_close(fd);
  CHKF("open result past end", w_path_open(d, 0, L("f"), 0, RW, RW, 0, BADP));
  uint32_t probe1, probe2; wopen("f", 0, 0, RW, 0, &probe1); w_fd_close(probe1); w_path_open(d, 0, L("f"), 0, RW, RW, 0, BADP); wopen("f", 0, 0, RW, 0, &probe2);
  CHK("the refused open left no descriptor", probe2, probe1); w_fd_close(probe2);
  CHKF("open path past end", w_path_open(d, 0, BADP, 3, 0, RW, RW, 0, P(&fd)));
  CHK("open from a closed number", w_path_open(200, 0, L("f"), 0, RW, RW, 0, P(&fd)), ERR(BADF));
  CHK("open from a file", w_path_open(open("f", O_RDONLY), 0, L("f"), 0, RW, RW, 0, P(&fd)), ERR(NOTDIR));
  CHK("open2", w_path_open2(d, 0, L("f"), 0, RW, RW, 0, 1, P(&fd2)), 0);
  __wasi_fdflagsext_t x = 0; w_fd_fdflags_get(fd2, P(&x)); CHK("open2 cloexec", x, 1); w_fd_close(fd2);
  CHK("open2 without", w_path_open2(d, 0, L("f"), 0, RW, RW, 0, 0, P(&fd2)), 0); w_fd_fdflags_get(fd2, P(&x)); CHK("open2 no cloexec", x, 0); w_fd_close(fd2);
  CHK("open2 missing", w_path_open2(d, 0, L("no"), 0, RW, RW, 0, 0, P(&fd2)), ERR(NOENT));
  CHKF("open2 result past end", w_path_open2(d, 0, L("f"), 0, RW, RW, 0, 0, BADP));
}

static void stats (void) {
  CHK("stat file", stat_("f", 0), 0); CHK("type", s.filetype, __WASI_FILETYPE_REGULAR_FILE); CHK("size", s.size, 6); CHK("nlink", s.nlink, 1); CHK("dev", s.dev, 1);
  CHKT("atim and ctim equal mtim until set", s.atim == s.mtim && s.ctim == s.mtim && s.mtim > 1735689600ull * 1000000000ull);
  uint64_t ino = s.ino; CHKT("inode set", ino != 0); stat_("f", 0); CHK("inode stable", s.ino, ino);
  CHK("stat folder", stat_("a", 0), 0); CHK("folder type", s.filetype, __WASI_FILETYPE_DIRECTORY);
  CHK("stat dot", stat_(".", 0), 0); CHK("stat missing", stat_("no", 0), ERR(NOENT)); CHK("stat empty", stat_("", 0), ERR(NOENT));
  CHK("stat under file", stat_("f/x", 0), ERR(NOTDIR)); CHK("stat file slash", stat_("f/", 0), ERR(NOTDIR));
  CHKF("stat past end", w_path_filestat_get(d, 0, L("f"), BADP));
  CHKF("stat straddles", w_path_filestat_get(d, 0, L("f"), BADP - 40));
  CHKF("stat path past end", w_path_filestat_get(d, 0, BADP, 3, P(&s)));
  CHK("stat closed", w_path_filestat_get(200, 0, L("f"), P(&s)), ERR(BADF));
  CHK("times mtime", w_path_filestat_set_times(d, 0, L("f"), 0, 5000000000ull, __WASI_FSTFLAGS_MTIM), 0);
  stat_("f", 0); CHK("mtime", s.mtim, 5000000000ull);
  CHK("times atime", w_path_filestat_set_times(d, 0, L("f"), 6000000000ull, 0, __WASI_FSTFLAGS_ATIM), 0);
  stat_("f", 0); CHK("atime", s.atim, 6000000000ull); CHK("mtime kept", s.mtim, 5000000000ull);
  CHK("times now", w_path_filestat_set_times(d, 0, L("f"), 0, 0, __WASI_FSTFLAGS_MTIM_NOW), 0); stat_("f", 0); CHKT("now", s.mtim > 1735689600ull * 1000000000ull);
  CHK("times atim both", w_path_filestat_set_times(d, 0, L("f"), 0, 0, 3), ERR(INVAL));
  CHK("times mtim both", w_path_filestat_set_times(d, 0, L("f"), 0, 0, 12), ERR(INVAL));
  CHK("times missing", w_path_filestat_set_times(d, 0, L("no"), 0, 0, 0), ERR(NOENT));
  CHK("times folder", w_path_filestat_set_times(d, 0, L("a"), 1000000000ull, 2000000000ull, 5), 0); stat_("a", 0); CHK("folder mtime", s.mtim, 2000000000ull);
  CHKF("times path past end", w_path_filestat_set_times(d, 0, BADP, 3, 0, 0, 0));
}

static void names (void) {
  make("r1", "one"); make("r2", "two");
  CHK("rename", ren("r1", "r3"), 0); CHK("old gone", stat_("r1", 0), ERR(NOENT)); CHK("new there", stat_("r3", 0), 0);
  CHK("rename onto a file", ren("r3", "r2"), 0); stat_("r2", 0); CHK("size of the moved", s.size, 3);
  CHK("rename to itself", ren("r2", "r2"), 0); CHK("still there", stat_("r2", 0), 0);
  CHK("rename missing", ren("no", "x"), ERR(NOENT)); CHK("rename into nowhere", ren("r2", "no/x"), ERR(NOENT));
  CHK("rename file onto folder", ren("r2", "a"), ERR(ISDIR));
  mk("d1"); mk("d2"); make("d2/in", "x");
  CHK("rename folder onto file", ren("d1", "r2"), ERR(NOTDIR)); CHK("rename folder onto full folder", ren("d1", "d2"), ERR(NOTEMPTY));
  CHK("rename into itself", ren("d2", "d2/sub"), ERR(INVAL));
  CHK("rename folder onto empty folder", ren("d2", "d1"), 0); CHK("moved inside", stat_("d1/in", 0), 0); CHK("source folder gone", stat_("d2", 0), ERR(NOENT));
  CHK("rename dot", ren("a/.", "zz"), ERR(BUSY));
  CHK("rename closed", w_path_rename(200, L("r2"), d, L("q")), ERR(BADF)); CHK("rename closed target", w_path_rename(d, L("r2"), 200, L("q")), ERR(BADF));
  CHKF("rename old past end", w_path_rename(d, BADP, 2, d, L("q"))); CHKF("rename new past end", w_path_rename(d, L("r2"), d, BADP, 2));

  CHK("unlink", un("r2"), 0); CHK("unlinked", stat_("r2", 0), ERR(NOENT)); CHK("unlink again", un("r2"), ERR(NOENT));
  CHK("unlink folder", un("a"), ERR(ISDIR)); CHK("unlink dot", un("."), ERR(ISDIR));
  make("u", "u"); CHK("unlink with slash", un("u/"), ERR(NOTDIR)); CHK("unlink empty", un(""), ERR(NOENT));
  CHK("unlink closed", w_path_unlink_file(200, L("u")), ERR(BADF)); CHKF("unlink past end", w_path_unlink_file(d, BADP, 1));
  uint32_t fd; wopen("u", 0, 0, RW, 0, &fd); CHK("unlink open file", un("u"), 0);
  char b[4]; CHK("read after unlink", w_fd_pread(fd, P(iv(b, 1)), 1, 0, P(&n)), 0); CHKT("data kept", n == 1 && b[0] == 'u');
  w_fd_filestat_get(fd, P(&s)); CHK("unlinked nlink", s.nlink, 0); w_fd_close(fd);
}

static void links (void) {
  char buf[64];
  make("t", "target");
  CHK("symlink", sym("t", "s"), 0); CHK("symlink again", sym("t", "s"), ERR(EXIST)); CHK("symlink over file", sym("x", "t"), ERR(EXIST));
  CHK("symlink empty target", sym("", "s2"), ERR(NOENT)); CHK("symlink empty name", sym("t", ""), ERR(NOENT));
  CHK("symlink no parent", sym("t", "no/s"), ERR(NOENT));
  CHKF("symlink target past end", w_path_symlink(BADP, 3, d, L("s3"))); CHKF("symlink name past end", w_path_symlink(L("t"), d, BADP, 3));
  CHK("readlink", rl("s", buf, 64), 0); CHK("readlink length", n, 1); CHKT("readlink text", buf[0] == 't');
  CHK("symlink long target", sym("aaaaaaaaaa", "s4"), 0);
  buf[4] = 'z'; CHK("readlink short", rl("s4", buf, 4), 0); CHK("readlink cut", n, 4); CHKT("readlink wrote no more", buf[4] == 'z');
  CHK("readlink room 0", rl("s", buf, 0), ERR(INVAL)); CHK("readlink of a file", rl("t", buf, 64), ERR(INVAL));
  CHK("readlink missing", rl("no", buf, 64), ERR(NOENT)); CHK("readlink of folder", rl("a", buf, 64), ERR(INVAL));
  CHKF("readlink buffer past end", w_path_readlink(d, L("s"), BADP, 4, P(&n))); CHKF("readlink count past end", w_path_readlink(d, L("s"), P(buf), 4, BADP));
  CHK("stat link follows", stat_("s", 1), 0); CHK("followed type", s.filetype, __WASI_FILETYPE_REGULAR_FILE); CHK("followed size", s.size, 6);
  CHK("stat link itself", stat_("s", 0), 0); CHK("link type", s.filetype, __WASI_FILETYPE_SYMBOLIC_LINK); CHK("link size", s.size, 1);
  uint32_t fd; CHK("open through link", wopen("s", 1, 0, RW, 0, &fd), 0); w_fd_close(fd);
  CHK("open link without following", wopen("s", 0, 0, RW, 0, &fd), ERR(LOOP));
  CHK("dangling", sym("nothing", "dg"), 0); CHK("stat dangling", stat_("dg", 1), ERR(NOENT)); CHK("lstat dangling", stat_("dg", 0), 0);
  CHK("open excl dangling", wopen("dg", 1, __WASI_OFLAGS_CREAT | __WASI_OFLAGS_EXCL, RW, 0, &fd), ERR(EXIST));
  CHK("open creates through dangling", wopen("dg", 1, __WASI_OFLAGS_CREAT, RW, 0, &fd), 0); w_fd_close(fd); CHK("made the target", stat_("nothing", 0), 0);
  sym("l2", "l1"); sym("l1", "l2"); CHK("loop stat", stat_("l1", 1), ERR(LOOP)); CHK("loop lstat", stat_("l1", 0), 0); CHK("loop open", wopen("l1", 1, 0, RW, 0, &fd), ERR(LOOP));
  sym("a", "dl"); CHK("folder through link", stat_("dl/", 0), 0); CHK("followed folder", s.filetype, __WASI_FILETYPE_DIRECTORY);
  CHK("rmdir a link", rm("dl"), ERR(NOTDIR)); CHK("unlink a link", un("dl"), 0); CHK("the folder stays", stat_("a", 0), 0);
  CHK("rename a link", ren("s", "s9"), 0); stat_("s9", 0); CHK("still a link", s.filetype, __WASI_FILETYPE_SYMBOLIC_LINK);

  CHK("link", ln("t", 0, "h"), 0); stat_("t", 0); CHK("nlink 2", s.nlink, 2); uint64_t ino = s.ino; stat_("h", 0); CHK("same inode", s.ino, ino);
  CHK("link again", ln("t", 0, "h"), ERR(EXIST)); CHK("link missing", ln("no", 0, "h2"), ERR(NOENT)); CHK("link a folder", ln("a", 0, "h3"), ERR(PERM));
  CHK("link into nowhere", ln("t", 0, "no/h"), ERR(NOENT));
  CHK("write through h", wopen("h", 0, __WASI_OFLAGS_TRUNC, RW, 0, &fd), 0); w_fd_write(fd, P(cv("zz", 2)), 1, P(&n)); w_fd_close(fd);
  stat_("t", 0); CHK("t sees it", s.size, 2);
  CHK("unlink one name", un("t"), 0); CHK("other stays", stat_("h", 0), 0); CHK("nlink back to 1", s.nlink, 1);
  CHK("link to a link", ln("s9", 0, "h4"), 0); stat_("h4", 0); CHK("linked the link", s.filetype, __WASI_FILETYPE_SYMBOLIC_LINK);
  CHK("link closed old", w_path_link(200, 0, L("h"), d, L("h5")), ERR(BADF)); CHK("link closed new", w_path_link(d, 0, L("h"), 200, L("h5")), ERR(BADF));
  CHKF("link old past end", w_path_link(d, 0, BADP, 1, d, L("h5"))); CHKF("link new past end", w_path_link(d, 0, L("h"), d, BADP, 2));
}

// The entries of a folder read with a buffer of `room`, one call after the other: their names in order, "name/type " each.
static int list (int fd, int room, char *out, int outsize) {
  unsigned char b[4096]; uint64_t cookie = 0; int count = 0, at = 0; out[0] = 0;
  for (int round = 0; round < 200; round++) {
    uint32_t used = 0; int e = w_fd_readdir(fd, P(b), room, cookie, P(&used)); if (e) return -e;
    CHKT("readdir used within buffer", used <= (uint32_t)room);
    uint32_t i = 0; int got = 0;
    while (i + sizeof(__wasi_dirent_t) <= used) {
      __wasi_dirent_t h; memcpy(&h, b + i, sizeof h);
      if (i + sizeof h + h.d_namlen > used) break;
      at += snprintf(out + at, outsize - at, "%.*s/%d ", (int)h.d_namlen, b + i + sizeof h, h.d_type);
      cookie = h.d_next; count++; got++; i += sizeof h + h.d_namlen;
    }
    if (used < (uint32_t)room) return count;
    if (!got) return -1000;  // a buffer that fits no whole entry: the program asks for a larger one
  }
  return -1001;
}

static void readdirs (void) {
  mk("ls"); mk("ls/sub"); make("ls/one", "1"); make("ls/two", "2"); sym("one", "ls/ln");
  uint32_t fd; CHK("open ls", wopen("ls", 0, __WASI_OFLAGS_DIRECTORY, __WASI_RIGHTS_FD_READDIR | __WASI_RIGHTS_FD_FILESTAT_GET, 0, &fd), 0);
  char all[512], small[512]; int c = list(fd, 4096, all, sizeof all);
  CHK("entries with . and ..", c, 6);
  CHKT("has each with its type", strstr(all, "sub/3 ") && strstr(all, "one/4 ") && strstr(all, "two/4 ") && strstr(all, "ln/7 ") && strstr(all, "./3 ") && strstr(all, "../3 "));
  CHK("one entry at a time", list(fd, 30, small, sizeof small), 6); CHKT("same list", !strcmp(all, small));
  CHK("room 40", list(fd, 40, small, sizeof small), 6); CHKT("same list 40", !strcmp(all, small));
  unsigned char b[64]; uint32_t used = 99;
  CHK("cookie past end", w_fd_readdir(fd, P(b), 64, 1000, P(&used)), 0); CHK("nothing", used, 0);
  CHK("room 0", w_fd_readdir(fd, P(b), 0, 0, P(&used)), 0); CHK("nothing 0", used, 0);
  CHK("cut entry fills the buffer", w_fd_readdir(fd, P(b), 10, 0, P(&used)), 0); CHK("filled", used, 10);
  CHKF("readdir buffer past end", w_fd_readdir(fd, BADP, 64, 0, P(&used)));
  CHKF("readdir used past end", w_fd_readdir(fd, P(b), 64, 0, BADP));
  CHK("readdir a file", w_fd_readdir(open("f", O_RDONLY), P(b), 64, 0, P(&used)), ERR(NOTDIR));
  CHK("readdir closed", w_fd_readdir(200, P(b), 64, 0, P(&used)), ERR(BADF));
  make("ls/three", "3"); CHK("sees a new file", list(fd, 4096, all, sizeof all), 7);
  un("ls/three"); CHK("and its end", list(fd, 4096, all, sizeof all), 6);
  w_fd_close(fd);
  mk("empty"); uint32_t e; wopen("empty", 0, __WASI_OFLAGS_DIRECTORY, __WASI_RIGHTS_FD_READDIR, 0, &e); CHK("empty folder", list(e, 4096, all, sizeof all), 2); w_fd_close(e);
}

int main (void) {
  mkdir("work", 0700); chdir("work"); d = open(".", O_RDONLY | O_DIRECTORY);
  folders(); files(); stats(); names(); links(); readdirs(); done(); return 0;
}
