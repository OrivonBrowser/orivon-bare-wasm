// The descriptor calls on a file, a folder, a pipe and a closed number, with every argument wrong in turn.
// linux: no, calls the WASI and WASIX imports by hand; each errno is the one the WASI and WASIX specifications name
// covers: w:fd_read w:fd_pread w:fd_write w:fd_pwrite w:fd_seek w:fd_tell w:fd_close w:fd_sync w:fd_datasync
// covers: w:fd_filestat_set_size w:fd_fdstat_get w:fd_prestat_get w:fd_prestat_dir_name w:fd_fdstat_set_flags
// covers: w:fd_allocate w:fd_advise w:fd_filestat_get w:fd_filestat_set_times w:fd_fdstat_set_rights
// covers: w:fd_renumber w:fd_dup w:fd_dup2 w:fd_fdflags_get w:fd_fdflags_set
#include "w.h"
#include <fcntl.h>
#include <sys/stat.h>

static __wasi_filesize_t fsize;
static __wasi_filestat_t sbuf;

static __wasi_filestat_t st (int fd) { __wasi_filestat_t s; memset(&s, 0xee, sizeof s); CHK("filestat_get", w_fd_filestat_get(fd, P(&s)), 0); return s; }

static void rw (void) {
  int fd = open("f", O_CREAT | O_TRUNC | O_RDWR, 0600);
  uint32_t n = 99; char a[8] = "abcd", b[8] = "efghij", r1[3], r2[8];
  __wasi_ciovec_t w[2] = {{(void *)a, 4}, {(void *)b, 6}};
  CHK("write two", w_fd_write(fd, P(w), 2, P(&n)), 0); CHK("write count", n, 10);
  CHK("write none", w_fd_write(fd, P(w), 0, P(&n)), 0); CHK("write none count", n, 0);
  CHK("write empty iov", w_fd_write(fd, P(cv((void *)a, 0)), 1, P(&n)), 0); CHK("write empty count", n, 0);
  __wasi_filesize_t off = 1;
  CHK("tell", w_fd_tell(fd, P(&off)), 0); CHK("tell value", off, 10);
  CHK("seek set", w_fd_seek(fd, 2, 0, P(&off)), 0); CHK("seek value", off, 2);
  __wasi_iovec_t r[2] = {{(void *)r1, 3}, {(void *)r2, 8}};
  CHK("read two", w_fd_read(fd, P(r), 2, P(&n)), 0); CHK("read count", n, 8);
  CHKT("read data", !memcmp(r1, "cde", 3) && !memcmp(r2, "fghij", 5));
  CHK("read at end", w_fd_read(fd, P(r), 2, P(&n)), 0); CHK("read at end count", n, 0);
  CHK("seek end", w_fd_seek(fd, -3, 2, P(&off)), 0); CHK("seek end value", off, 7);
  CHK("seek cur", w_fd_seek(fd, -2, 1, P(&off)), 0); CHK("seek cur value", off, 5);
  CHK("seek before start", w_fd_seek(fd, -100, 1, P(&off)), ERR(INVAL));
  CHK("seek bad whence", w_fd_seek(fd, 0, 3, P(&off)), ERR(INVAL));
  CHK("seek whence -1", w_fd_seek(fd, 0, -1, P(&off)), ERR(INVAL));
  w_fd_tell(fd, P(&off)); CHK("offset kept after errors", off, 5);
  CHK("seek past end", w_fd_seek(fd, 100, 0, P(&off)), 0); CHK("past end value", off, 100);
  CHK("read past end", w_fd_read(fd, P(r), 1, P(&n)), 0); CHK("read past end count", n, 0);
  w_fd_seek(fd, 0, 0, P(&off));

  char p[16] = {0}; __wasi_iovec_t pr = {(void *)p, 4};
  CHK("pread", w_fd_pread(fd, P(&pr), 1, 4, P(&n)), 0); CHK("pread count", n, 4); CHKT("pread data", !memcmp(p, "efgh", 4));
  w_fd_tell(fd, P(&off)); CHK("pread keeps offset", off, 0);
  CHK("pread at end", w_fd_pread(fd, P(&pr), 1, 10, P(&n)), 0); CHK("pread at end count", n, 0);
  CHK("pread far", w_fd_pread(fd, P(&pr), 1, 1ll << 40, P(&n)), 0); CHK("pread far count", n, 0);
  CHK("pread offset 2^64-1", w_fd_pread(fd, P(&pr), 1, -1, P(&n)), ERR(INVAL));
  __wasi_ciovec_t pw = {(void *)"ZZ", 2};
  CHK("pwrite", w_fd_pwrite(fd, P(&pw), 1, 1, P(&n)), 0); CHK("pwrite count", n, 2);
  w_fd_tell(fd, P(&off)); CHK("pwrite keeps offset", off, 0);
  w_fd_pread(fd, P(&pr), 1, 0, P(&n)); CHKT("pwrite data", !memcmp(p, "aZZd", 4));
  CHK("pwrite past end", w_fd_pwrite(fd, P(&pw), 1, 20, P(&n)), 0);
  CHK("size after", st(fd).size, 22);
  { __wasi_iovec_t h = {(void *)p, 4}; w_fd_pread(fd, P(&h), 1, 14, P(&n)); CHKT("the hole is zeros", n == 4 && !p[0] && !p[1] && !p[2] && !p[3]); }
  CHK("pwrite offset 2^64-1", w_fd_pwrite(fd, P(&pw), 1, -1, P(&n)), ERR(INVAL));

  CHKF("read iovs past end", w_fd_read(fd, BADP, 1, P(&n)));
  CHKF("read buffer past end", w_fd_read(fd, P(iv((void *)(uintptr_t)BADP, 4)), 1, P(&n)));
  CHKF("read buffer straddles", w_fd_read(fd, P(iv((void *)(uintptr_t)(BADP - 2), 4)), 1, P(&n)));
  CHKF("read nread past end", w_fd_read(fd, P(r), 1, BADP2));
  CHKF("write iovs past end", w_fd_write(fd, BADP, 1, P(&n)));
  CHKF("write buffer past end", w_fd_write(fd, P(cv((void *)(uintptr_t)BADP, 4)), 1, P(&n)));
  { int e = w_fd_write(fd, P(cv(a, 0xffffffffu)), 1, P(&n)); CHKT("write buffer length 2^32-1", e == ERR(INVAL) || e == ERR(FAULT) || e == 78); }
  CHKF("write nwritten past end", w_fd_write(fd, P(w), 1, BADP2));
  { int e = w_fd_write(fd, P(w), -1, P(&n)); CHKT("write iovs_len 2^32-1", e == ERR(INVAL) || e == ERR(FAULT) || e == 78); }
  { int e = w_fd_read(fd, P(r), -1, P(&n)); CHKT("read iovs_len 2^32-1", e == ERR(INVAL) || e == ERR(FAULT) || e == 78); }
  CHKF("pread buffer past end", w_fd_pread(fd, P(iv((void *)(uintptr_t)BADP, 4)), 1, 0, P(&n)));
  CHKF("pwrite buffer past end", w_fd_pwrite(fd, P(cv((void *)(uintptr_t)BADP, 4)), 1, 0, P(&n)));
  CHKF("tell past end", w_fd_tell(fd, BADP));
  CHKF("seek past end of memory", w_fd_seek(fd, 0, 0, BADP));
  CHK("still works", w_fd_pread(fd, P(&pr), 1, 0, P(&n)), 0); CHKT("data unharmed", n == 4 && !memcmp(p, "aZZd", 4));

  CHK("sync", w_fd_sync(fd), 0); CHK("datasync", w_fd_datasync(fd), 0);
  CHK("advise", w_fd_advise(fd, 0, 0, 0), 0);
  for (int a2 = 1; a2 <= 5; a2++) CHK("advise all", w_fd_advise(fd, 4, 100, a2), 0);
  CHK("advise 6", w_fd_advise(fd, 0, 0, 6), ERR(INVAL));
  CHK("advise -1", w_fd_advise(fd, 0, 0, -1), ERR(INVAL));

  CHK("set_size grow", w_fd_filestat_set_size(fd, 100), 0); CHK("grown", st(fd).size, 100);
  CHK("set_size shrink", w_fd_filestat_set_size(fd, 3), 0); CHK("shrunk", st(fd).size, 3);
  { int e = w_fd_filestat_set_size(fd, 1ll << 62); CHKT("set_size 2^62", e == ERR(FBIG) || e == ERR(INVAL) || e == ERR(NOSPC)); }
  { int e = w_fd_filestat_set_size(fd, -1); CHKT("set_size 2^64-1", e == ERR(FBIG) || e == ERR(INVAL) || e == ERR(NOSPC)); }
  CHK("size unharmed", st(fd).size, 3);
  CHK("allocate", w_fd_allocate(fd, 10, 20), 0); CHK("allocated", st(fd).size, 30);
  CHK("allocate inside", w_fd_allocate(fd, 0, 5), 0); CHK("allocate keeps size", st(fd).size, 30);
  CHK("allocate len 0", w_fd_allocate(fd, 0, 0), ERR(INVAL));
  { int e = w_fd_allocate(fd, 1ll << 62, 1ll << 62); CHKT("allocate huge", e == ERR(FBIG) || e == ERR(INVAL) || e == ERR(NOSPC)); }
  CHK("size after huge allocate", st(fd).size, 30);
  CHK("close", w_fd_close(fd), 0); CHK("close again", w_fd_close(fd), ERR(BADF));
}

static void statfl (void) {
  int fd = open("s", O_CREAT | O_TRUNC | O_RDWR, 0600);
  w_fd_write(fd, P(cv((void *)"12345", 5)), 1, P(&scrap));
  __wasi_filestat_t s = st(fd);
  CHK("type file", s.filetype, __WASI_FILETYPE_REGULAR_FILE); CHK("nlink", s.nlink, 1); CHK("size", s.size, 5);
  CHKT("mtime is now", s.mtim > 1735689600ull * 1000000000ull);
  CHKF("filestat past end", w_fd_filestat_get(fd, BADP));
  CHKF("filestat straddles", w_fd_filestat_get(fd, BADP - 32));
  CHK("set mtime", w_fd_filestat_set_times(fd, 0, 1000000000ull, __WASI_FSTFLAGS_MTIM), 0);
  CHK("mtime set", st(fd).mtim, 1000000000ull);
  CHK("set atime", w_fd_filestat_set_times(fd, 2000000000ull, 0, __WASI_FSTFLAGS_ATIM), 0);
  s = st(fd); CHK("atime set", s.atim, 2000000000ull); CHK("mtime kept", s.mtim, 1000000000ull);
  CHK("set both", w_fd_filestat_set_times(fd, 3000000000ull, 4000000000ull, 5), 0);
  s = st(fd); CHK("both atime", s.atim, 3000000000ull); CHK("both mtime", s.mtim, 4000000000ull);
  CHK("set nothing", w_fd_filestat_set_times(fd, 1, 1, 0), 0);
  CHK("nothing changed", st(fd).mtim, 4000000000ull);
  CHK("set now", w_fd_filestat_set_times(fd, 0, 0, __WASI_FSTFLAGS_ATIM_NOW | __WASI_FSTFLAGS_MTIM_NOW), 0);
  s = st(fd); CHKT("now", s.mtim > 1735689600ull * 1000000000ull && s.atim > 1735689600ull * 1000000000ull);
  CHK("atim and atim_now", w_fd_filestat_set_times(fd, 0, 0, 3), ERR(INVAL));
  CHK("mtim and mtim_now", w_fd_filestat_set_times(fd, 0, 0, 12), ERR(INVAL));
  { int e = w_fd_filestat_set_times(fd, 0, 0, 16); CHKT("unknown flag", e == 0 || e == ERR(INVAL)); }

  __wasi_fdstat_t f; memset(&f, 0xee, sizeof f);
  CHK("fdstat", w_fd_fdstat_get(fd, P(&f)), 0);
  CHK("fdstat type", f.fs_filetype, __WASI_FILETYPE_REGULAR_FILE); CHK("fdstat flags", f.fs_flags, 0);
  CHKT("fdstat rights", (f.fs_rights_base & __WASI_RIGHTS_FD_READ) && (f.fs_rights_base & __WASI_RIGHTS_FD_WRITE));
  CHKF("fdstat past end", w_fd_fdstat_get(fd, BADP));
  CHK("set append", w_fd_fdstat_set_flags(fd, __WASI_FDFLAGS_APPEND), 0);
  w_fd_fdstat_get(fd, P(&f)); CHKT("append shows", f.fs_flags & __WASI_FDFLAGS_APPEND);
  w_fd_seek(fd, 0, 0, P(&fsize));
  w_fd_write(fd, P(cv((void *)"X", 1)), 1, P(&scrap));
  CHK("append writes at the end", st(fd).size, 6);
  CHK("set nonblock", w_fd_fdstat_set_flags(fd, __WASI_FDFLAGS_NONBLOCK), 0);
  w_fd_fdstat_get(fd, P(&f)); CHKT("flags replaced", (f.fs_flags & (__WASI_FDFLAGS_APPEND | __WASI_FDFLAGS_NONBLOCK)) == __WASI_FDFLAGS_NONBLOCK);
  { int e = w_fd_fdstat_set_flags(fd, 0x40); CHKT("set unknown flags", e == 0 || e == ERR(INVAL)); }
  CHK("set flags none", w_fd_fdstat_set_flags(fd, 0), 0);

  __wasi_fdflagsext_t x = 9;
  CHK("fdflags_get", w_fd_fdflags_get(fd, P(&x)), 0); CHK("no cloexec", x, 0);
  CHK("fdflags_set", w_fd_fdflags_set(fd, 1), 0); w_fd_fdflags_get(fd, P(&x)); CHK("cloexec set", x, 1);
  CHK("fdflags_set 0", w_fd_fdflags_set(fd, 0), 0); w_fd_fdflags_get(fd, P(&x)); CHK("cloexec cleared", x, 0);
  { int e = w_fd_fdflags_set(fd, 2); CHKT("fdflags_set unknown", e == 0 || e == ERR(INVAL)); }
  CHKF("fdflags_get past end", w_fd_fdflags_get(fd, BADP));
  w_fd_close(fd);
}

static void dups (void) {
  int fd = open("d", O_CREAT | O_TRUNC | O_RDWR, 0600);
  w_fd_write(fd, P(cv((void *)"0123456789", 10)), 1, P(&scrap));
  uint32_t d = 0, e2 = 0, n; __wasi_filesize_t off;
  CHK("dup", w_fd_dup(fd, P(&d)), 0); CHKT("dup is new", d != fd && d > 2);
  w_fd_seek(fd, 3, 0, P(&off)); w_fd_tell(d, P(&off)); CHK("dup shares the offset", off, 3);
  CHKF("dup result past end", w_fd_dup(fd, BADP));
  uint32_t probe = 0; w_fd_dup(fd, P(&probe)); CHK("the failed dup left no descriptor", probe, d + 1); w_fd_close(probe);
  CHK("dup2 min 40", w_fd_dup2(fd, 40, 0, P(&e2)), 0); CHK("dup2 takes the lowest from 40", e2, 40);
  __wasi_fdflagsext_t x; w_fd_fdflags_get(40, P(&x)); CHK("dup2 without cloexec", x, 0);
  CHK("dup2 again", w_fd_dup2(fd, 40, 1, P(&e2)), 0); CHK("dup2 next", e2, 41); w_fd_fdflags_get(41, P(&x)); CHK("dup2 cloexec", x, 1);
  CHK("dup2 min -1", w_fd_dup2(fd, -1, 0, P(&e2)), ERR(INVAL));
  CHK("dup2 min 2^30", w_fd_dup2(fd, 1 << 30, 0, P(&e2)), ERR(INVAL));
  CHKF("dup2 result past end", w_fd_dup2(fd, 50, 0, BADP));
  CHK("renumber", w_fd_renumber(d, 41), 0); CHK("renumber leaves the source open, as under Wasmer", w_fd_close(d), 0);
  w_fd_tell(41, P(&off)); CHK("renumbered shares offset", off, 3);
  CHK("renumber to itself", w_fd_renumber(41, 41), 0); CHK("itself still open", w_fd_tell(41, P(&off)), 0);
  CHK("renumber closed source", w_fd_renumber(d, 40), ERR(BADF)); CHK("target kept", w_fd_tell(40, P(&off)), 0);
  { int e = w_fd_renumber(40, 99); CHKT("renumber to a closed number", e == 0 || e == ERR(BADF)); }
  CHK("renumber to -1", w_fd_renumber(41, -1), ERR(BADF));
  w_fd_close(fd); w_fd_close(40); w_fd_close(41); w_fd_close(99);
}

static void closed_and_kinds (void) {
  uint32_t n; __wasi_filesize_t off; __wasi_filestat_t s; __wasi_fdstat_t f; __wasi_prestat_t pre; __wasi_fdflagsext_t x;
  __wasi_iovec_t r = {(void *)&n, 4}; __wasi_ciovec_t w = {(void *)"a", 1};
  int bad[] = {200, -1, 0x7fffffff};
  for (int i = 0; i < 3; i++) {
    int b = bad[i];
    CHK("closed read", w_fd_read(b, P(&r), 1, P(&n)), ERR(BADF)); CHK("closed write", w_fd_write(b, P(&w), 1, P(&n)), ERR(BADF));
    CHK("closed pread", w_fd_pread(b, P(&r), 1, 0, P(&n)), ERR(BADF)); CHK("closed pwrite", w_fd_pwrite(b, P(&w), 1, 0, P(&n)), ERR(BADF));
    CHK("closed seek", w_fd_seek(b, 0, 0, P(&off)), ERR(BADF)); CHK("closed tell", w_fd_tell(b, P(&off)), ERR(BADF));
    CHK("closed close", w_fd_close(b), ERR(BADF)); CHK("closed sync", w_fd_sync(b), ERR(BADF)); CHK("closed datasync", w_fd_datasync(b), ERR(BADF));
    CHK("closed set_size", w_fd_filestat_set_size(b, 1), ERR(BADF)); CHK("closed filestat", w_fd_filestat_get(b, P(&s)), ERR(BADF));
    CHK("closed times", w_fd_filestat_set_times(b, 0, 0, 0), ERR(BADF)); CHK("closed fdstat", w_fd_fdstat_get(b, P(&f)), ERR(BADF));
    CHK("closed set_flags", w_fd_fdstat_set_flags(b, 0), ERR(BADF)); CHK("closed rights", w_fd_fdstat_set_rights(b, 0, 0), ERR(BADF));
    CHK("closed advise", w_fd_advise(b, 0, 0, 0), ERR(BADF)); CHK("closed allocate", w_fd_allocate(b, 0, 1), ERR(BADF));
    CHK("closed dup", w_fd_dup(b, P(&n)), ERR(BADF)); CHK("closed dup2", w_fd_dup2(b, 3, 0, P(&n)), ERR(BADF));
    CHK("closed fdflags_get", w_fd_fdflags_get(b, P(&x)), ERR(BADF)); CHK("closed fdflags_set", w_fd_fdflags_set(b, 0), ERR(BADF));
    CHK("closed prestat", w_fd_prestat_get(b, P(&pre)), ERR(BADF)); CHK("closed prestat name", w_fd_prestat_dir_name(b, P(&n), 4), ERR(BADF));
  }
  uint32_t rd, wr; int p[2]; CHK("pipe", pipe(p), 0); rd = p[0]; wr = p[1];
  CHK("pipe seek", w_fd_seek(rd, 0, 1, P(&off)), ERR(SPIPE)); CHK("pipe tell", w_fd_tell(wr, P(&off)), ERR(SPIPE));
  CHK("pipe pread", w_fd_pread(rd, P(&r), 1, 0, P(&n)), ERR(SPIPE)); CHK("pipe pwrite", w_fd_pwrite(wr, P(&w), 1, 0, P(&n)), ERR(SPIPE));
  CHK("pipe sync", w_fd_sync(wr), ERR(INVAL)); CHK("pipe datasync", w_fd_datasync(wr), ERR(INVAL));
  CHK("pipe advise", w_fd_advise(rd, 0, 0, 0), ERR(SPIPE));
  CHK("pipe allocate", w_fd_allocate(wr, 0, 1), ERR(SPIPE));
  CHK("pipe set_size", w_fd_filestat_set_size(wr, 1), ERR(INVAL));
  { int e = w_fd_read(wr, P(&r), 1, P(&n)); CHKT("read the writing end", e == ERR(BADF) || e == ERR(NOTCAPABLE)); }
  { int e = w_fd_write(rd, P(&w), 1, P(&n)); CHKT("write the reading end", e == ERR(BADF) || e == ERR(NOTCAPABLE)); }
  close(rd);
  CHK("write with no reader", w_fd_write(wr, P(&w), 1, P(&n)), ERR(PIPE)); close(wr);

  int dir = open(".", O_RDONLY | O_DIRECTORY);
  CHK("folder read", w_fd_read(dir, P(&r), 1, P(&n)), ERR(ISDIR));
  { int e = w_fd_write(dir, P(&w), 1, P(&n)); CHKT("folder write", e == ERR(BADF) || e == ERR(ISDIR) || e == ERR(NOTCAPABLE)); }
  CHK("folder filestat", w_fd_filestat_get(dir, P(&s)), 0); CHK("folder type", s.filetype, __WASI_FILETYPE_DIRECTORY);
  CHKT("folder allocate", w_fd_allocate(dir, 0, 1) != 0);
  { int e = w_fd_filestat_set_size(dir, 0); CHKT("folder set_size", e == ERR(BADF) || e == ERR(ISDIR) || e == ERR(INVAL) || e == ERR(NOTCAPABLE)); }
  close(dir);

  int ro = open("f", O_RDONLY);
  { int e = w_fd_write(ro, P(&w), 1, P(&n)); CHKT("write read only", e == ERR(BADF) || e == ERR(NOTCAPABLE)); }
  { int e = w_fd_filestat_set_size(ro, 0); CHKT("set_size read only", e == ERR(BADF) || e == ERR(INVAL) || e == ERR(NOTCAPABLE)); }
  close(ro);
  int wo = open("f", O_WRONLY);
  { int e = w_fd_read(wo, P(&r), 1, P(&n)); CHKT("read write only", e == ERR(BADF) || e == ERR(NOTCAPABLE)); }
  close(wo);
}

static void rights (void) {
  int fd = open("r", O_CREAT | O_TRUNC | O_RDWR, 0600);
  __wasi_fdstat_t f; w_fd_fdstat_get(fd, P(&f));
  uint32_t n; __wasi_ciovec_t w = {(void *)"abc", 3}; char buf[4]; __wasi_iovec_t r = {(void *)buf, 3};
  w_fd_write(fd, P(&w), 1, P(&n));
  uint64_t base = f.fs_rights_base & ~(uint64_t)__WASI_RIGHTS_FD_WRITE;
  CHK("drop write", w_fd_fdstat_set_rights(fd, base, f.fs_rights_inheriting), 0);
  CHK("write refused", w_fd_write(fd, P(&w), 1, P(&n)), ERR(NOTCAPABLE));
  CHK("pwrite refused", w_fd_pwrite(fd, P(&w), 1, 0, P(&n)), ERR(NOTCAPABLE));
  CHK("read still works", w_fd_pread(fd, P(&r), 1, 0, P(&n)), 0); CHK("read count", n, 3);
  CHK("write cannot come back", w_fd_fdstat_set_rights(fd, f.fs_rights_base, f.fs_rights_inheriting), ERR(NOTCAPABLE));
  CHK("drop read", w_fd_fdstat_set_rights(fd, base & ~(uint64_t)__WASI_RIGHTS_FD_READ, 0), 0);
  CHK("read refused", w_fd_read(fd, P(&r), 1, P(&n)), ERR(NOTCAPABLE));
  CHK("drop seek", w_fd_fdstat_set_rights(fd, 0, 0), 0);
  CHK("tell refused", w_fd_tell(fd, P(&fsize)), ERR(NOTCAPABLE));
  CHK("datasync refused", w_fd_datasync(fd), ERR(NOTCAPABLE));
  CHK("filestat refused", w_fd_filestat_get(fd, P(&sbuf)), ERR(NOTCAPABLE));
  CHK("times refused", w_fd_filestat_set_times(fd, 0, 0, 0), ERR(NOTCAPABLE));
  CHK("advise refused", w_fd_advise(fd, 0, 0, 0), ERR(NOTCAPABLE));
  CHK("set_flags refused", w_fd_fdstat_set_flags(fd, 0), ERR(NOTCAPABLE));
  CHK("pread refused", w_fd_pread(fd, P(&r), 1, 0, P(&n)), ERR(NOTCAPABLE));
  CHK("seek refused", w_fd_seek(fd, 0, 0, P(&fsize)), ERR(NOTCAPABLE));
  CHK("set_size refused", w_fd_filestat_set_size(fd, 1), ERR(NOTCAPABLE));
  CHK("sync refused", w_fd_sync(fd), ERR(NOTCAPABLE));
  CHK("allocate refused", w_fd_allocate(fd, 0, 1), ERR(NOTCAPABLE));
  CHK("close still works", w_fd_close(fd), 0);
  // A folder's path calls are refused too, each by its own right.
  CHK("mkdir sub", mkdir("sub", 0700), 0);
  int dir = open("sub", O_RDONLY | O_DIRECTORY);
  w_fd_fdstat_get(dir, P(&f));
  CHK("drop folder rights", w_fd_fdstat_set_rights(dir, __WASI_RIGHTS_FD_READDIR, 0), 0);
  CHK("mkdir refused", w_path_create_directory(dir, P("x"), 1), ERR(NOTCAPABLE));
  CHK("unlink refused", w_path_unlink_file(dir, P("x"), 1), ERR(NOTCAPABLE));
  CHK("rmdir refused", w_path_remove_directory(dir, P("x"), 1), ERR(NOTCAPABLE));
  CHK("rename refused", w_path_rename(dir, P("x"), 1, dir, P("y"), 1), ERR(NOTCAPABLE));
  CHK("symlink refused", w_path_symlink(P("x"), 1, dir, P("y"), 1), ERR(NOTCAPABLE));
  CHK("readlink refused", w_path_readlink(dir, P("x"), 1, P(buf), 4, P(&n)), ERR(NOTCAPABLE));
  CHK("stat refused", w_path_filestat_get(dir, 0, P("x"), 1, P(&sbuf)), ERR(NOTCAPABLE));
  CHK("open refused", w_path_open(dir, 0, P("x"), 1, 0, __WASI_RIGHTS_FD_READ, 0, 0, P(&n)), ERR(NOTCAPABLE));
  CHK("folder stat refused", w_fd_filestat_get(dir, P(&sbuf)), ERR(NOTCAPABLE));
  close(dir);
}

static void preopens (void) {
  __wasi_prestat_t pre; uint32_t found = 0; char name[256];
  // The C library has moved the folders out of sight, to numbers from 0x7fff0000 on.
  CHK("no folder at 3", w_fd_prestat_get(3, P(&pre)), ERR(BADF));
  for (int fd = 0x7fff0000; fd < 0x7fff0008; fd++) {
    if (w_fd_prestat_get(fd, P(&pre))) continue;
    found++;
    CHK("prestat tag", pre.tag, __WASI_PREOPENTYPE_DIR);
    uint32_t len = pre.u.dir.pr_name_len; CHKT("prestat length", len > 0 && len < sizeof name);
    memset(name, 'x', sizeof name);
    CHK("prestat name", w_fd_prestat_dir_name(fd, P(name), len), 0);
    CHKT("name is a path", name[0] == '/' || name[0] == '.');
    CHK("prestat name long buffer", w_fd_prestat_dir_name(fd, P(name), sizeof name), 0);
    { int e = w_fd_prestat_dir_name(fd, P(name), len - 1); CHKT("prestat name short", e == ERR(NAMETOOLONG) || e == ERR(INVAL)); }
    CHKF("prestat name past end", w_fd_prestat_dir_name(fd, BADP, len));
    CHKF("prestat past end", w_fd_prestat_get(fd, BADP));
  }
  CHKT("there is a preopen", found > 0);
  int f = open("f", O_RDONLY);
  CHK("prestat of a file", w_fd_prestat_get(f, P(&pre)), ERR(BADF)); CHK("prestat name of a file", w_fd_prestat_dir_name(f, P(name), 10), ERR(BADF));
  CHK("prestat of stdout", w_fd_prestat_get(1, P(&pre)), ERR(BADF));
  close(f);
}

#include <signal.h>
int main (void) { signal(SIGPIPE, SIG_IGN); rw(); statfl(); dups(); closed_and_kinds(); rights(); preopens(); done(); return 0; }
