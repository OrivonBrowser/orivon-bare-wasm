// Processes and signals by hand: exec, spawn, fork, join, the ids, the signal calls, and the program's 64 processes.
// linux: no, calls the WASI and WASIX imports by hand
// build: fork
// limit: 90
// covers: w:proc_exit2 w:proc_exec w:proc_exec2 w:proc_exec3 w:proc_exec4 w:proc_id w:proc_parent w:proc_fork w:proc_fork_env
// covers: w:proc_join w:proc_spawn w:proc_spawn2 w:proc_spawn3 w:proc_raise w:callback_signal w:proc_signal
// covers: w:proc_raise_interval w:proc_signals_get w:proc_signals_sizes_get
#include "w.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <signal.h>
#include <wasi/api_wasix.h>

#define SELF "/proc/self/exe"
#define S(x) P(x), (int32_t)strlen(x)
static uint32_t n;

static volatile int got_signal, got_count;
static void never (int sig) { (void)sig; }
__attribute__((export_name("row_signal"))) void row_signal (int sig) { got_signal = sig; got_count++; }

// What a child ends as: exit code, or 1000 + the signal; -errno where the join fails.
static int join (uint32_t pid, int flags, uint32_t *who) {
  __wasi_option_pid_t p; __wasi_join_status_t st; memset(&st, 0xee, sizeof st);
  p.tag = pid ? __WASI_OPTION_SOME : __WASI_OPTION_NONE; p.u.some = pid;
  int e = w_proc_join(P(&p), flags, P(&st)); if (e) return -e;
  if (who) *who = p.tag ? p.u.some : 0;
  if (st.tag == __WASI_JOIN_STATUS_TYPE_EXIT_NORMAL) return st.u.exit_normal;
  if (st.tag == __WASI_JOIN_STATUS_TYPE_EXIT_SIGNAL) return 1000 + st.u.exit_signal.signal;
  if (st.tag == __WASI_JOIN_STATUS_TYPE_NOTHING) return 2000;
  return 3000 + st.tag;
}

static int child (int argc, char **argv) {
  const char *what = argv[1];
  if (!strcmp(what, "exit")) w_proc_exit2(atoi(argv[2]));
  if (!strcmp(what, "args")) return argc == 4 && !strcmp(argv[2], "one") && !strcmp(argv[3], "two words") ? 0 : 9;
  if (!strcmp(what, "env")) { const char *v = getenv("ROW"); return v && !strcmp(v, argv[2]) && getenv("HOME_OF_PARENT") == NULL ? 0 : 9; }
  if (!strcmp(what, "keeps")) return getenv("ROW_KEPT") ? 0 : 9;
  if (!strcmp(what, "ids")) { uint32_t me = 0, pp = 0; w_proc_id(P(&me)); w_proc_parent(me, P(&pp)); return me == (uint32_t)atoi(argv[2]) || pp != (uint32_t)atoi(argv[2]) ? 9 : 0; }
  if (!strcmp(what, "sleep")) { w_thread_sleep(60000000000ull); return 7; }
  if (!strcmp(what, "cwd")) { char b[256]; getcwd(b, sizeof b); return strstr(b, "sub") ? 0 : 9; }
  if (!strcmp(what, "fds")) { char b[8] = {0}; int fd = atoi(argv[2]); return read(fd, b, 7) == 3 && !strcmp(b, "abc") ? 0 : 9; }
  if (!strcmp(what, "closed")) return fcntl(atoi(argv[2]), F_GETFD) == -1 ? 0 : 9;
  if (!strcmp(what, "sigs")) {
    uint32_t c = 99; if (w_proc_signals_sizes_get(P(&c))) return 9;
    uint8_t buf[256]; memset(buf, 0, sizeof buf); if (w_proc_signals_get(P(buf))) return 8;
    if ((int)c != atoi(argv[2])) return 40 + c;
    for (uint32_t i = 0; i < c; i++) if (buf[2 * i] == 10 && buf[2 * i + 1] == 1) return 0;
    return c ? 7 : 0;
  }
  return 99;
}

static void ids (void) {
  uint32_t me = 0, pp = 0, other = 0;
  CHK("proc_id", w_proc_id(P(&me)), 0); CHKT("pid", me > 0); CHKF("proc_id past end", w_proc_id(BADP));
  CHK("parent of me", w_proc_parent(me, P(&pp)), 0); CHKF("parent result past end", w_proc_parent(me, BADP));
  { int e = w_proc_parent(99999, P(&other)); CHKT("parent of nothing", e == ERR(SRCH) || e == ERR(BADF)); }
}

static void exits (void) {
  int codes[] = {0, 1, 3, 127, 255};
  for (int i = 0; i < 5; i++) {
    pid_t pid = fork(); if (!pid) w_proc_exit2(codes[i]);
    CHK("exit2 code", join(pid, 0, 0), codes[i]);
  }
  CHK("join again", join(12345, 0, 0), -ERR(CHILD));
  CHK("join with no child", join(0, 0, 0), -ERR(CHILD));
  CHK("nonblock with no child", join(0, 1, 0), -ERR(CHILD));
  __wasi_option_pid_t p = {0}; __wasi_join_status_t st;
  CHKF("join pid past end", w_proc_join(BADP, 0, P(&st)));
  CHKF("join status past end", w_proc_join(P(&p), 0, BADP));
  { int e = w_proc_join(P(&p), 8, P(&st)); CHKT("join unknown flags", e == ERR(INVAL) || e == ERR(CHILD)); }
}

static void forks (void) {
  uint32_t pid = 999; static int shared = 5;
  CHK("fork", w_proc_fork(1, P(&pid)), 0);
  if (pid == 0) { shared = 6; w_proc_exit2(shared == 6 ? 11 : 12); }
  CHKT("child pid in parent", pid > 0); CHK("child exit", join(pid, 0, 0), 11); CHK("parent memory kept", shared, 5);
  CHKF("fork result past end", w_proc_fork(1, BADP));
  CHK("no child from the refused fork", join(0, 1, 0), -ERR(CHILD));
  // As under Wasmer, vfork by hand: the call answers in the child, which proc_exit2 leaves, returning into the parent.
  // (The C library jumps back to vfork with setjmp; the pid is written before the child goes on.)
  pid = 0; CHK("fork_env", w_proc_fork_env(P(&pid)), 0); CHKT("the child's pid is written", pid > 0);
  { uint32_t mine = 0; w_proc_id(P(&mine)); CHK("the thread answers as the child", mine, pid); }
  { uint32_t second = 0, now = 0; CHK("vfork inside a vfork", w_proc_fork_env(P(&second)), 0); w_proc_id(P(&now)); CHK("the thread answers as the child's child", now, second); w_proc_exit2(14); CHK("the child's child", join(second, 0, 0), 14); }
  w_proc_exit2(13);
  CHK("vfork child", join(pid, 0, 0), 13);
  pid = fork(); if (!pid) { w_thread_sleep(100000000); w_proc_exit2(4); }
  uint32_t who = 9; CHK("nonblock running", join(pid, 1, &who), 2000);
  CHK("any child", join(0, 0, &who), 4); CHK("which", who, pid);
}

static void execs (void) {
  pid_t pid; uint32_t me = 0; w_proc_id(P(&me));
  const char *a = "p\nargs\none\ntwo words", *env = "ROW=v\nOTHER=1";
  if (!(pid = fork())) { w_proc_exec(S(SELF), S(a)); w_proc_exit2(50); }
  CHK("exec", join(pid, 0, 0), 0);
  if (!(pid = fork())) { w_proc_exec2(S(SELF), S("p\nenv\nv"), S(env)); w_proc_exit2(50); }
  CHK("exec2 whole environment", join(pid, 0, 0), 0);
  if (!(pid = fork())) { w_proc_exec(S("/no/such/program"), S("p")); w_proc_exit2(50); }
  { int c = join(pid, 0, 0); CHKT("exec of nothing ends the child", c > 0 && c != 50); }
  if (!(pid = fork())) { int e = w_proc_exec3(S(SELF), S("p\nenv\nv"), S(env), 0, 0, 0); w_proc_exit2(e); }
  CHK("exec3", join(pid, 0, 0), 0);
  if (!(pid = fork())) { int e = w_proc_exec3(S("/no/such"), S("p"), S(env), 0, 0, 0); w_proc_exit2(e); }
  CHK("exec3 missing", join(pid, 0, 0), ERR(NOENT));
  if (!(pid = fork())) { int e = w_proc_exec3(S("exe"), S("p\nenv\nv"), S(env), 1, S("/proc/self")); w_proc_exit2(e); }
  CHK("exec3 search path", join(pid, 0, 0), 0);
  if (!(pid = fork())) { int e = w_proc_exec3(S("exe"), S("p"), S(env), 1, S("/nowhere")); w_proc_exit2(e); }
  CHK("exec3 search finds nothing", join(pid, 0, 0), ERR(NOENT));
  const char *argv4[] = {"p", "args", "one", "two words"}, *envp4[] = {"ROW=v", "OTHER=1"}, *argvE[] = {"p", "env", "v"};
  if (!(pid = fork())) { int e = w_proc_exec4(S(SELF), P(argv4), 4, P(envp4), 2, 0, 0, 0); w_proc_exit2(e); }
  CHK("exec4", join(pid, 0, 0), 0);
  if (!(pid = fork())) { int e = w_proc_exec4(S(SELF), P(argvE), 3, P(envp4), 2, 0, 0, 0); w_proc_exit2(e); }
  CHK("exec4 whole environment", join(pid, 0, 0), 0);
  if (!(pid = fork())) { int e = w_proc_exec4(S("/no/such"), P(argv4), 4, P(envp4), 2, 0, 0, 0); w_proc_exit2(e); }
  CHK("exec4 missing", join(pid, 0, 0), ERR(NOENT));
  if (!(pid = fork())) { int e = w_proc_exec4(S(SELF), BADP, 4, P(envp4), 2, 0, 0, 0); w_proc_exit2(e == 21 || e == 78 ? 0 : e); }
  CHK("exec4 argv past end", join(pid, 0, 0), 0);
  if (!(pid = fork())) { int e = w_proc_exec3(BADP, 4, S("p"), S(env), 0, 0, 0); w_proc_exit2(e == 21 || e == 78 ? 0 : e); }
  CHK("exec3 name past end", join(pid, 0, 0), 0);
}

static void spawns (void) {
  __wasi_process_handles_t h; uint32_t pid = 0, me = 0; w_proc_id(P(&me));
  CHK("spawn", w_proc_spawn(S(SELF), 0, S("p\nargs\none\ntwo words"), S(""), 1, 1, 1, S(""), P(&h)), 0);
  CHK("spawned exit", join(h.pid, 0, 0), 0);
  CHK("spawn missing", w_proc_spawn(S("/no/such"), 0, S("p"), S(""), 1, 1, 1, S(""), P(&h)), ERR(NOENT));
  CHKF("spawn handles past end", w_proc_spawn(S(SELF), 0, S("p\nexit\n0"), S(""), 1, 1, 1, S(""), BADP));
  CHK("no child from that", join(0, 1, 0), -ERR(CHILD));
  CHK("spawn working dir", w_proc_spawn(S(SELF), 0, S("p\ncwd"), S(""), 1, 1, 1, S("sub"), P(&h)), 0); CHK("child cwd", join(h.pid, 0, 0), 0);
  CHK("spawn piped", w_proc_spawn(S(SELF), 0, S("p\nexit\n3"), S(""), 0, 0, 0, S(""), P(&h)), 0);
  // The three option_fd fields, named as stdio's own macros are: read by their places (tag, then the number at 4).
  const uint8_t *raw = (const uint8_t *)&h;
  for (int i = 0; i < 3; i++) { CHK("piped handle", raw[4 + 8 * i], __WASI_OPTION_SOME); close(*(const int *)(raw + 8 + 8 * i)); }
  CHK("piped exit", join(h.pid, 0, 0), 3);

  const char *env = "ROW=v";
  CHK("spawn2", w_proc_spawn2(S(SELF), S("p\nenv\nv"), S(env), 0, 0, 0, 0, 0, 0, 0, P(&pid)), 0); CHK("spawn2 env", join(pid, 0, 0), 0);
  CHK("spawn2 search", w_proc_spawn2(S("exe"), S("p\nexit\n5"), S(env), 0, 0, 0, 0, 1, S("/proc/self"), P(&pid)), 0); CHK("spawn2 search exit", join(pid, 0, 0), 5);
  CHK("spawn2 missing", w_proc_spawn2(S("/no/such"), S("p"), S(env), 0, 0, 0, 0, 0, 0, 0, P(&pid)), ERR(NOENT));
  CHKF("spawn2 pid past end", w_proc_spawn2(S(SELF), S("p\nexit\n0"), S(env), 0, 0, 0, 0, 0, 0, 0, BADP));
  CHK("no child from that", join(0, 1, 0), -ERR(CHILD));

  int file = open("given", O_CREAT | O_RDWR | O_TRUNC, 0600); write(file, "abc", 3); lseek(file, 0, SEEK_SET);
  __wasi_proc_spawn_fd_op_t ops[3]; memset(ops, 0, sizeof ops);
  ops[0].cmd = __WASI_PROC_SPAWN_FD_OP_NAME_DUP2; ops[0].src_fd = file; ops[0].fd = 30;
  ops[1].cmd = __WASI_PROC_SPAWN_FD_OP_NAME_CLOSE; ops[1].fd = file;
  CHK("spawn2 fd ops", w_proc_spawn2(S(SELF), S("p\nfds\n30"), S(env), P(ops), 2, 0, 0, 0, 0, 0, P(&pid)), 0); CHK("fd at 30", join(pid, 0, 0), 0);
  char s30[8]; snprintf(s30, sizeof s30, "%d", file); char args[32]; snprintf(args, sizeof args, "p\nclosed\n%d", file);
  CHK("spawn2 close op", w_proc_spawn2(S(SELF), S(args), S(env), P(&ops[1]), 1, 0, 0, 0, 0, 0, P(&pid)), 0); CHK("closed in child", join(pid, 0, 0), 0);
  ops[2].cmd = __WASI_PROC_SPAWN_FD_OP_NAME_OPEN; ops[2].fd = 31; ops[2].path = (uint8_t *)"given"; ops[2].path_len = 5; ops[2].fs_rights_base = __WASI_RIGHTS_FD_READ;
  CHK("spawn2 open op", w_proc_spawn2(S(SELF), S("p\nfds\n31"), S(env), P(&ops[2]), 1, 0, 0, 0, 0, 0, P(&pid)), 0); CHK("opened in child", join(pid, 0, 0), 0);
  __wasi_proc_spawn_fd_op_t bad = ops[0]; bad.src_fd = 200;
  CHK("spawn2 dup of closed", w_proc_spawn2(S(SELF), S("p"), S(env), P(&bad), 1, 0, 0, 0, 0, 0, P(&pid)), ERR(BADF));
  close(file);

  __wasi_signal_disposition_t disp = { .sig = 10, .disp = __WASI_DISPOSITION_IGNORE };
  CHK("spawn2 ignored", w_proc_spawn2(S(SELF), S("p\nsigs\n1"), S(env), 0, 0, P(&disp), 1, 0, 0, 0, P(&pid)), 0); CHK("child lists USR1 ignored", join(pid, 0, 0), 0);
  CHK("spawn2 none ignored", w_proc_spawn2(S(SELF), S("p\nsigs\n0"), S(env), 0, 0, 0, 0, 0, 0, 0, P(&pid)), 0); CHK("child lists none", join(pid, 0, 0), 0);
  disp.disp = __WASI_DISPOSITION_DEFAULT;
  CHK("spawn2 default", w_proc_spawn2(S(SELF), S("p\nsigs\n0"), S(env), 0, 0, P(&disp), 1, 0, 0, 0, P(&pid)), 0); CHK("default not listed", join(pid, 0, 0), 0);

  const char *argv3[] = {"p", "args", "one", "two words"}, *envp3[] = {"ROW=v"}, *argvE[] = {"p", "env", "v"};
  CHK("spawn3", w_proc_spawn3(S(SELF), P(argv3), 4, P(envp3), 1, 0, 0, 0, 0, 0, 0, 0, P(&pid)), 0); CHK("spawn3 args", join(pid, 0, 0), 0);
  CHK("spawn3 env", w_proc_spawn3(S(SELF), P(argvE), 3, P(envp3), 1, 0, 0, 0, 0, 0, 0, 0, P(&pid)), 0); CHK("spawn3 whole env", join(pid, 0, 0), 0);
  CHK("spawn3 missing", w_proc_spawn3(S("/no/such"), P(argv3), 4, P(envp3), 1, 0, 0, 0, 0, 0, 0, 0, P(&pid)), ERR(NOENT));
  CHKF("spawn3 argv past end", w_proc_spawn3(S(SELF), BADP, 4, P(envp3), 1, 0, 0, 0, 0, 0, 0, 0, P(&pid)));
  CHKF("spawn3 pid past end", w_proc_spawn3(S(SELF), P(argv3), 4, P(envp3), 1, 0, 0, 0, 0, 0, 0, 0, BADP));
  CHK("no child from that", join(0, 1, 0), -ERR(CHILD));
  const char *argvI[] = {"p", "ids", "1"};
  CHK("spawn3 parent", w_proc_spawn3(S(SELF), P(argvI), 3, P(envp3), 1, 0, 0, 0, 0, 0, 0, 0, P(&pid)), 0); CHKT("child ran", join(pid, 0, 0) >= 0);

  uint32_t kids[80]; int made = 0, e = 0;
  const char *slp[] = {"p", "sleep"};
  for (; made < 80; made++) if ((e = w_proc_spawn3(S(SELF), P(slp), 2, P(envp3), 1, 0, 0, 0, 0, 0, 0, 0, P(&kids[made])))) break;
  CHK("64 processes at once, then EAGAIN", e, ERR(AGAIN)); CHK("with the parent", made, 63);
  for (int i = 0; i < made; i++) CHK("kill", w_proc_signal(kids[i], 9), 0);
  for (int i = 0; i < made; i++) CHK("killed", join(kids[i], 0, 0), 1009);
  CHK("room again", w_proc_spawn3(S(SELF), P(argv3), 4, P(envp3), 1, 0, 0, 0, 0, 0, 0, 0, P(&pid)), 0); CHK("again ran", join(pid, 0, 0), 0);
}

static void signals (void) {
  uint32_t me = 0; w_proc_id(P(&me));
  // The library's own dispositions say these are caught: then the callback given here takes them in its stead.
  signal(SIGUSR1, never); signal(SIGUSR2, never);
  w_callback_signal(S("row_signal"));
  CHK("raise USR1", w_proc_raise(10), 0); w_sched_yield(); CHK("handler ran", got_signal, 10); CHK("once", got_count, 1);
  CHK("raise 0", w_proc_raise(0), 0); w_sched_yield(); CHK("nothing for 0", got_count, 1);
  CHK("raise 100", w_proc_raise(100), ERR(INVAL)); CHK("raise -1", w_proc_raise(-1), ERR(INVAL));
  CHK("signal self", w_proc_signal(me, 12), 0); w_sched_yield(); CHK("got 12", got_signal, 12);
  CHK("signal nothing", w_proc_signal(99999, 10), ERR(SRCH)); CHK("probe nothing", w_proc_signal(99999, 0), ERR(SRCH));
  CHK("probe self", w_proc_signal(me, 0), 0); CHK("bad signal", w_proc_signal(me, 100), ERR(INVAL));
  got_count = 0;
  CHK("interval once", w_proc_raise_interval(10, 30000000, 0), 0); w_thread_sleep(120000000); w_sched_yield(); CHK("fired once", got_count, 1);
  got_count = 0;
  CHK("interval repeats", w_proc_raise_interval(10, 30000000, 1), 0);
  for (int i = 0; i < 20; i++) { w_thread_sleep(20000000); w_sched_yield(); }
  CHKT("fired several times", got_count >= 3);
  CHK("interval 0 stops", w_proc_raise_interval(10, 0, 0), 0); w_thread_sleep(50000000); w_sched_yield(); int c = got_count;
  w_thread_sleep(120000000); w_sched_yield(); CHK("stopped", got_count, c);
  CHK("interval bad signal", w_proc_raise_interval(100, 1000000, 0), ERR(INVAL));
  uint32_t cnt = 9; CHK("none ignored here", w_proc_signals_sizes_get(P(&cnt)), 0); CHK("zero", cnt, 0);
  CHKF("sizes past end", w_proc_signals_sizes_get(BADP));
  uint32_t pid; const char *slp[] = {"p", "sleep"}, *envp[] = {"ROW=v"};
  w_proc_spawn3(S(SELF), P(slp), 2, P(envp), 1, 0, 0, 0, 0, 0, 0, 0, P(&pid));
  CHK("TERM a child", w_proc_signal(pid, 15), 0); CHK("child ended by TERM", join(pid, 0, 0), 1015);
}

int main (int argc, char **argv) {
  if (argc > 1) return child(argc, argv);
  mkdir("sub", 0700);
  ids(); exits(); forks(); execs(); spawns(); signals(); done(); return 0;
}
