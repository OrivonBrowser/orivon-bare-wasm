/* What uv.h asks about the computer, and a two-way stream at fd 3, on the host. Each line says what was answered; the last
 * is PASS or FAIL. The stream is a socketpair the test puts at fd 3 itself, as the host does for a real program. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <uv.h>

static int failed;
#define CHECK(x) do { if (!(x)) { failed = 1; printf("not ok, line %d: %s\n", __LINE__, #x); } } while (0)

static char got[16];
static int reads, writes;
static void alloc(uv_handle_t* h, size_t n, uv_buf_t* b) { static char s[64]; *b = uv_buf_init(s, sizeof(s)); }
static void on_read(uv_stream_t* h, ssize_t n, const uv_buf_t* b) {
  if (n > 0) { memcpy(got, b->base, n); reads++; }
  uv_close((uv_handle_t*) h, NULL);
}
static void on_write(uv_write_t* r, int status) { if (status == 0) writes++; }

static void fd3(void) {
  int sv[2], i;
  uv_pipe_t pipe;
  uv_write_t req;
  uv_buf_t buf = uv_buf_init("ping", 4);
  char back[8] = "";

  while (open("/dev/null", O_RDONLY) < 2) {}
  CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
  /* Move one end to 3, and the other out of the way first. */
  i = fcntl(sv[1], F_DUPFD, 10);
  if (sv[0] != 3) { CHECK(dup2(sv[0], 3) == 3); close(sv[0]); }
  sv[1] = i;
  CHECK((fcntl(3, F_GETFL) & O_ACCMODE) == O_RDWR);
  CHECK(uv_pipe_init(uv_default_loop(), &pipe, 0) == 0);
  CHECK(uv_pipe_open(&pipe, 3) == 0);
  CHECK(uv_is_readable((uv_stream_t*) &pipe));
  CHECK(uv_is_writable((uv_stream_t*) &pipe));
  CHECK(uv_write(&req, (uv_stream_t*) &pipe, &buf, 1, on_write) == 0);
  CHECK(write(sv[1], "pong", 4) == 4);
  CHECK(uv_read_start((uv_stream_t*) &pipe, alloc, on_read) == 0);
  uv_run(uv_default_loop(), UV_RUN_DEFAULT);
  CHECK(read(sv[1], back, sizeof(back)) == 4 && memcmp(back, "ping", 4) == 0);
  CHECK(reads == 1 && writes == 1 && memcmp(got, "pong", 4) == 0);
  printf("fd 3: wrote %.4s, read %.4s\n", back, got);
}

static void statfs_cb(void) {
  uv_fs_t req;
  int r = uv_fs_statfs(NULL, &req, "/", NULL);
  printf("statfs: %s\n", r == 0 ? "ok" : uv_err_name(r));
  CHECK(r == 0 || r == UV_ENOSYS);
  if (r == 0) CHECK(((uv_statfs_t*) req.ptr)->f_frsize > 0);
  uv_fs_req_cleanup(&req);
}

int main(void) {
  uv_interface_address_t* ifs;
  uv_cpu_info_t* cpus;
  uv_utsname_t u;
  char s[512];
  size_t n, rss;
  double load[3], up;
  int count, i, r, prio;

  r = uv_interface_addresses(&ifs, &count);
  CHECK(r == 0);
  printf("interfaces: %d\n", count);
  for (i = 0; i < count; i++) {
    uv_ip_name((struct sockaddr*) &ifs[i].address, s, sizeof(s));
    printf("  %s %s internal=%d\n", ifs[i].name, s, ifs[i].is_internal);
  }
  uv_free_interface_addresses(ifs, count);
  CHECK(uv_cpu_info(&cpus, &count) == 0 && count > 0 && count == (int) uv_available_parallelism());
  printf("cpus: %d, model %s, speed %d\n", count, cpus[0].model, cpus[0].speed);
  uv_free_cpu_info(cpus, count);
  printf("memory: total %llu free %llu constrained %llu available %llu\n", (unsigned long long) uv_get_total_memory(),
         (unsigned long long) uv_get_free_memory(), (unsigned long long) uv_get_constrained_memory(),
         (unsigned long long) uv_get_available_memory());
  CHECK(uv_resident_set_memory(&rss) == 0 && rss > 0);
  uv_loadavg(load);
  CHECK(load[0] == 0 && load[1] == 0 && load[2] == 0);
#if __has_include(<sys/inotify.h>)  /* The C library of libc/: it has sysinfo(). */
  CHECK(uv_uptime(&up) == 0 && up >= 1 && uv_get_total_memory() > 0);
#else
  CHECK(uv_uptime(&up) == UV_ENOSYS && uv_get_total_memory() == 0);
#endif
  n = sizeof(s);
  r = uv_exepath(s, &n);
  CHECK(r == 0 && n == strlen(s) && n > 0);
  printf("rss %zu, exepath %s\n", rss, r == 0 ? s : uv_err_name(r));
  n = sizeof(s);
  r = uv_if_indextoname(1, s, &n);
  printf("if_indextoname(1): %s\n", r == 0 ? s : uv_err_name(r));
  n = sizeof(s);
  CHECK(uv_if_indextoiid(1, s, &n) == r);
  CHECK(uv_os_gethostname(s, (n = sizeof(s), &n)) == 0);
  printf("hostname %s\n", s);
  CHECK(uv_os_uname(&u) == 0);
  printf("uname %s %s %s %s\n", u.sysname, u.release, u.version, u.machine);
  n = sizeof(s);
  r = uv_os_homedir(s, &n);
  printf("homedir %s\n", r == 0 ? s : uv_err_name(r));
  n = sizeof(s);
  CHECK(uv_os_tmpdir(s, &n) == 0);
  printf("tmpdir %s\n", s);
  CHECK(uv_os_getpriority(0, &prio) == 0 && prio == 0);
  statfs_cb();
  fd3();
  puts(failed ? "FAIL" : "PASS");
  return failed;
}
