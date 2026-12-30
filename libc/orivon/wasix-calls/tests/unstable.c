// The first WASI ABI, `wasi_unstable`, where it differs from preview1: the order of whence, the smaller filestat, the longer
// clock subscription.
// linux: no, calls the wasi_unstable imports by hand; layouts from the WASI unstable witx
#include "w.h"
#include <fcntl.h>

#define U(n) __attribute__((import_module("wasi_unstable"), import_name(#n))) n
int32_t U(fd_seek) (int32_t, int64_t, int32_t, int32_t);
int32_t U(fd_filestat_get) (int32_t, int32_t);
int32_t U(path_filestat_get) (int32_t, int32_t, int32_t, int32_t, int32_t);
int32_t U(poll_oneoff) (int32_t, int32_t, int32_t, int32_t);

typedef struct { uint64_t dev, ino; uint8_t type, pad[3]; uint32_t nlink; uint64_t size, atim, mtim, ctim; } old_stat;
typedef struct { uint64_t userdata; uint8_t tag, pad[7]; union { struct { uint64_t identifier; uint32_t id; uint32_t pad; uint64_t timeout, precision; uint16_t flags; } clock; uint32_t fd; } u; } old_sub;
_Static_assert(sizeof(old_stat) == 56 && sizeof(old_sub) == 56, "the old layouts");

int main (void) {
  int fd = open("u", O_CREAT | O_TRUNC | O_RDWR, 0600); write(fd, "0123456789", 10);
  uint64_t off = 0;
  CHK("seek set is 2", fd_seek(fd, 3, 2, P(&off)), 0); CHK("at 3", off, 3);
  CHK("seek cur is 0", fd_seek(fd, 2, 0, P(&off)), 0); CHK("at 5", off, 5);
  CHK("seek end is 1", fd_seek(fd, -1, 1, P(&off)), 0); CHK("at 9", off, 9);
  CHK("seek whence 3", fd_seek(fd, 0, 3, P(&off)), ERR(INVAL));
  CHKF("seek result past end", fd_seek(fd, 0, 0, BADP));
  struct { old_stat s; uint8_t guard[16]; } st; memset(&st, 0xee, sizeof st);
  CHK("filestat", fd_filestat_get(fd, P(&st.s)), 0); CHK("type", st.s.type, 4); CHK("nlink", st.s.nlink, 1); CHK("size", st.s.size, 10); CHKT("mtime", st.s.mtim > 1735689600ull * 1000000000ull);
  CHKT("nothing written past 56 bytes", st.guard[0] == 0xee && st.guard[7] == 0xee);
  CHKF("filestat past end", fd_filestat_get(fd, BADP));
  int dir = open(".", O_RDONLY | O_DIRECTORY);
  memset(&st, 0xee, sizeof st);
  CHK("path stat", path_filestat_get(dir, 0, P("u"), 1, P(&st.s)), 0); CHK("size by path", st.s.size, 10); CHKT("guard", st.guard[0] == 0xee);
  old_sub in[2]; memset(in, 0, sizeof in); uint8_t out[128]; uint32_t n = 0;
  in[0].userdata = 7; in[0].tag = 0; in[0].u.clock.identifier = 99; in[0].u.clock.id = 1; in[0].u.clock.timeout = 30000000;
  uint64_t t0, t1; w_clock_time_get(1, 1, P(&t0));
  CHK("sleep", poll_oneoff(P(in), P(out), 1, P(&n)), 0); w_clock_time_get(1, 1, P(&t1));
  CHK("one event", n, 1); CHK("its userdata", *(uint64_t *)out, 7); CHKT("slept 30 ms", t1 - t0 >= 29000000);
  memset(in, 0, sizeof in); in[0].userdata = 8; in[0].tag = 1; in[0].u.fd = fd; in[1].userdata = 9; in[1].tag = 0; in[1].u.clock.id = 1; in[1].u.clock.timeout = 1000000000ull;
  CHK("a file and a long clock", poll_oneoff(P(in), P(out), 2, P(&n)), 0); CHK("the file alone", n, 1); CHK("file userdata", *(uint64_t *)out, 8);
  CHKF("subscriptions past end", poll_oneoff(BADP, P(out), 1, P(&n)));
  done(); return 0;
}
