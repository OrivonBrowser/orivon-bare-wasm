// What a program asks about itself: arguments, environment, folder, clocks, random bytes, its thread; and proc_exit.
// linux: no, calls the WASI and WASIX imports by hand
// args: one two three
// env: ROW_A=1
// covers: w:args_get w:args_sizes_get w:environ_get w:environ_sizes_get w:proc_exit w:getcwd w:chdir w:proc_snapshot
// covers: w:random_get w:clock_time_set w:clock_time_get w:clock_res_get w:sched_yield w:thread_id w:thread_parallelism
#include "w.h"
#include <sys/stat.h>
#include <fcntl.h>

static void args_env (void) {
  uint32_t n = 99, size = 99;
  CHK("args_sizes_get", w_args_sizes_get(P(&n), P(&size)), 0);
  CHK("argc", n, 4);
  char *ptrs[8], buf[256]; memset(ptrs, 0, sizeof ptrs);
  CHK("args_get", w_args_get(P(ptrs), P(buf)), 0);
  uint32_t total = 0; for (uint32_t i = 0; i < n && i < 8; i++) total += strlen(ptrs[i]) + 1;
  CHK("args size is the bytes", size, total);
  CHKT("args values", n == 4 && !strcmp(ptrs[1], "one") && !strcmp(ptrs[2], "two") && !strcmp(ptrs[3], "three"));
  CHKT("args are packed in the buffer", ptrs[0] == buf && ptrs[1] == buf + strlen(buf) + 1);
  CHKF("args_sizes_get count past end", w_args_sizes_get(BADP, P(&size)));
  CHKF("args_sizes_get size past end", w_args_sizes_get(P(&n), BADP2));
  CHKF("args_sizes_get straddles", w_args_sizes_get(BADP - 2, P(&size)));
  CHKF("args_get ptrs past end", w_args_get(BADP, P(buf)));
  CHKF("args_get buf past end", w_args_get(P(ptrs), BADP - 3));

  uint32_t en = 0, esize = 0;
  CHK("environ_sizes_get", w_environ_sizes_get(P(&en), P(&esize)), 0);
  char **ep = calloc(en + 1, sizeof *ep), *eb = malloc(esize);
  CHK("environ_get", w_environ_get(P(ep), P(eb)), 0);
  int a = 0; uint32_t etotal = 0;
  for (uint32_t i = 0; i < en; i++) { a += !strcmp(ep[i], "ROW_A=1"); etotal += strlen(ep[i]) + 1; }
  CHK("environ has ROW_A", a, 1); CHK("environ size is the bytes", esize, etotal);
  CHKF("environ_sizes_get past end", w_environ_sizes_get(BADP, P(&esize)));
  CHKF("environ_sizes_get size past end", w_environ_sizes_get(P(&en), BADP2));
  CHKF("environ_get ptrs past end", w_environ_get(BADP, P(eb)));
  CHKF("environ_get buf past end", w_environ_get(P(ep), BADP - 1));
}

static void cwd (void) {
  char buf[4096]; uint32_t len = sizeof buf;
  CHK("getcwd", w_getcwd(P(buf), P(&len)), 0);
  CHKT("getcwd absolute", buf[0] == '/' && len >= 1);
  char first[4096]; snprintf(first, sizeof first, "%.*s", (int)strnlen(buf, len), buf);
  uint32_t n = strlen(first);
  uint32_t small = 0; CHK("getcwd length 0", w_getcwd(P(buf), P(&small)), ERR(RANGE));
  CHKT("getcwd says what it needs", small >= n);
  small = 1; if (n > 1) CHK("getcwd length 1", w_getcwd(P(buf), P(&small)), ERR(RANGE));
  len = sizeof buf; CHKF("getcwd buffer past end", w_getcwd(BADP, P(&len)));
  CHKF("getcwd length past end", w_getcwd(P(buf), BADP));

  CHK("mkdir", mkdir("cwd-dir", 0700), 0);
  CHK("chdir", w_chdir(P("cwd-dir"), 7), 0);
  len = sizeof buf; CHK("getcwd after", w_getcwd(P(buf), P(&len)), 0);
  char want[4200]; snprintf(want, sizeof want, "%s%scwd-dir", first, strcmp(first, "/") ? "/" : "");
  CHKT("getcwd is the new folder", !strncmp(buf, want, strlen(want)) && strnlen(buf, len) == strlen(want));
  CHK("chdir ..", w_chdir(P(".."), 2), 0);
  CHK("chdir missing", w_chdir(P("nothing-here"), 12), ERR(NOENT));
  CHK("chdir empty", w_chdir(P(""), 0), ERR(NOENT));
  int fd = open("cwd-file", O_CREAT | O_WRONLY, 0600); close(fd);
  CHK("chdir to a file", w_chdir(P("cwd-file"), 8), ERR(NOTDIR));
  static char longname[5000]; memset(longname, 'a', sizeof longname);
  CHK("chdir name too long", w_chdir(P(longname), 300), ERR(NAMETOOLONG));
  CHK("chdir path too long", w_chdir(P(longname), sizeof longname), ERR(NAMETOOLONG));
  CHKF("chdir past end", w_chdir(BADP, 4));
  { int e = w_chdir(P(longname), -1); CHKT("chdir length 2^32-1", e == ERR(NAMETOOLONG) || e == ERR(FAULT) || e == 78); }
  len = sizeof buf; w_getcwd(P(buf), P(&len));
  CHKT("cwd unchanged by failures", !strncmp(buf, first, strlen(first)) && strnlen(buf, len) == n);
}

static void clocks (void) {
  uint64_t t0 = 0, t1 = 0, res = 0;
  for (int id = 0; id <= 3; id++) {
    CHK("clock_res_get", w_clock_res_get(id, P(&res)), 0); CHKT("resolution is small and not 0", res > 0 && res <= 1000000000ull);
    CHK("clock_time_get", w_clock_time_get(id, 1, P(&t0)), 0);
    CHK("clock_time_get again", w_clock_time_get(id, 0, P(&t1)), 0);
    CHKT("clock goes forward", t1 >= t0);
  }
  w_clock_time_get(0, 1, P(&t0)); CHKT("realtime is after 2025", t0 > 1735689600ull * 1000000000ull);
  // Linux's clocks 4 to 11 are read too; 10 and past 11 are none.
  CHK("clock_res_get id 4", w_clock_res_get(4, P(&res)), 0);
  CHK("clock_time_get id 7", w_clock_time_get(7, 1, P(&t0)), 0);
  CHK("clock_res_get id 10", w_clock_res_get(10, P(&res)), ERR(INVAL));
  CHK("clock_res_get id 12", w_clock_res_get(12, P(&res)), ERR(INVAL));
  CHK("clock_res_get id -1", w_clock_res_get(-1, P(&res)), ERR(INVAL));
  CHK("clock_time_get id 12", w_clock_time_get(12, 1, P(&t0)), ERR(INVAL));
  CHK("clock_time_get id -1", w_clock_time_get(-1, 1, P(&t0)), ERR(INVAL));
  CHKF("clock_res_get past end", w_clock_res_get(0, BADP));
  CHKF("clock_time_get past end", w_clock_time_get(0, 1, BADP - 4));
  uint64_t m0, m1, r0, r1;
  w_clock_time_get(0, 1, P(&r0)); w_clock_time_get(1, 1, P(&m0));
  CHK("clock_time_set realtime", w_clock_time_set(0, r0 + 3600ull * 1000000000ull), 0);
  w_clock_time_get(0, 1, P(&r1)); w_clock_time_get(1, 1, P(&m1));
  CHKT("realtime moved an hour", r1 >= r0 + 3600ull * 1000000000ull && r1 < r0 + 3700ull * 1000000000ull);
  CHKT("monotonic did not move", m1 >= m0 && m1 < m0 + 60ull * 1000000000ull);
  time_t now = time(NULL); CHKT("time() agrees", (uint64_t)now >= r1 / 1000000000ull - 2 && (uint64_t)now < r1 / 1000000000ull + 60);
  CHK("clock_time_set back", w_clock_time_set(0, r0), 0);
  // WASIX sets any of its four clocks, for this process alone.
  w_clock_time_get(1, 1, P(&m0));
  CHK("clock_time_set monotonic", w_clock_time_set(1, m0 + 1000ull * 1000000000ull), 0);
  w_clock_time_get(1, 1, P(&m1)); CHKT("monotonic moved", m1 >= m0 + 1000ull * 1000000000ull && m1 < m0 + 1100ull * 1000000000ull);
  CHK("clock_time_set monotonic back", w_clock_time_set(1, m0), 0);
  CHK("clock_time_set id 4", w_clock_time_set(4, 0), ERR(INVAL));
}

static void rnd (void) {
  static unsigned char a[70000], b[70000];
  CHK("random_get", w_random_get(P(a), 32), 0); CHK("random_get again", w_random_get(P(b), 32), 0);
  CHKT("random differs", memcmp(a, b, 32));
  CHK("random_get length 0", w_random_get(P(a), 0), 0);
  CHK("random_get length 0 at end", w_random_get(BADP, 0), 0);
  memset(a, 0, sizeof a); a[69999] = 7;
  CHK("random_get 69999", w_random_get(P(a), 69999), 0);
  int zeros = 0; for (int i = 69000; i < 69999; i++) zeros += !a[i];
  CHKT("random fills past 64 KiB", zeros < 100 && a[69999] == 7);
  CHKF("random_get past end", w_random_get(BADP, 1));
  CHKF("random_get straddles", w_random_get(BADP - 8, 16));
  CHKF("random_get length 2^32-1", w_random_get(P(a), -1));
  CHK("after", w_random_get(P(a), 1), 0);
}

int main (void) {
  args_env(); cwd(); clocks(); rnd();
  CHK("sched_yield", w_sched_yield(), 0);
  uint32_t id = 0, par = 0;
  CHK("thread_id", w_thread_id(P(&id)), 0); CHKT("thread id positive", id > 0);
  CHKF("thread_id past end", w_thread_id(BADP));
  CHK("thread_parallelism", w_thread_parallelism(P(&par)), 0); CHKT("parallelism", par >= 1 && par <= 1024);
  CHKF("thread_parallelism past end", w_thread_parallelism(BADP));
  CHK("proc_snapshot", w_proc_snapshot(), 0);
  done(); w_proc_exit(42); return 1;
}
