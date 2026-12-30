// The /dev files of the table, each as its manual page says.
// covers: p:/dev/null p:/dev/zero p:/dev/urandom p:/dev/stdin p:/dev/fd/0 p:/dev/shm/ p:/dev/ptmx
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <unistd.h>
#include <termios.h>

static const char *nameof(int e) {
  switch (e) {
    case EPERM: return "EPERM";
    case ENOENT: return "ENOENT";
    case ESRCH: return "ESRCH";
    case EINTR: return "EINTR";
    case EIO: return "EIO";
    case ENXIO: return "ENXIO";
    case ENOEXEC: return "ENOEXEC";
    case EBADF: return "EBADF";
    case ECHILD: return "ECHILD";
    case EAGAIN: return "EAGAIN";
    case ENOMEM: return "ENOMEM";
    case EACCES: return "EACCES";
    case EFAULT: return "EFAULT";
    case EBUSY: return "EBUSY";
    case EEXIST: return "EEXIST";
    case EXDEV: return "EXDEV";
    case ENODEV: return "ENODEV";
    case ENOTDIR: return "ENOTDIR";
    case EISDIR: return "EISDIR";
    case EINVAL: return "EINVAL";
    case ENFILE: return "ENFILE";
    case EMFILE: return "EMFILE";
    case ENOTTY: return "ENOTTY";
    case EFBIG: return "EFBIG";
    case ENOSPC: return "ENOSPC";
    case ESPIPE: return "ESPIPE";
    case EROFS: return "EROFS";
    case EMLINK: return "EMLINK";
    case EPIPE: return "EPIPE";
    case ERANGE: return "ERANGE";
    case ENAMETOOLONG: return "ENAMETOOLONG";
    case ENOSYS: return "ENOSYS";
    case ENOTEMPTY: return "ENOTEMPTY";
    case ELOOP: return "ELOOP";
    case ENOTSUP: return "ENOTSUP";
    case 0: return "0";
  }
  return "other";
}
#define E(x) do { errno = 0; long r_ = (long)(x); printf("%-44s %ld %s\n", #x, r_, r_ < 0 ? nameof(errno) : ""); } while (0)

static void node(const char *p) {
  struct stat s;
  if (stat(p, &s)) { printf("%s %s\n", p, nameof(errno)); return; }
  printf("%s %s %u:%u size %lld access %d %d\n", p, S_ISCHR(s.st_mode) ? "chr" : S_ISDIR(s.st_mode) ? "dir" : "other", major(s.st_rdev), minor(s.st_rdev), S_ISCHR(s.st_mode) ? (long long)s.st_size : 0, access(p, R_OK), access(p, W_OK));
}

static void *reader(void *a) { char b[64]; for (int i = 0; i < 200; i++) if (read(*(int *)a, b, sizeof b) != 64) return (void *)1; return 0; }

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  node("/dev/null"); node("/dev/zero"); node("/dev/urandom"); node("/dev/random"); node("/dev/full"); node("/dev/tty"); node("/dev/ptmx"); node("/dev/shm");
  char b[8192]; struct iovec iv[2] = {{b, 3}, {b + 3, 5}};
  int n = open("/dev/null", O_RDWR), z = open("/dev/zero", O_RDWR), u = open("/dev/urandom", O_RDONLY), f = open("/dev/full", O_RDWR);
  E(read(n, b, 10)); E(write(n, b, 5000)); E(writev(n, iv, 2)); E(pread(n, b, 10, 100)); E(pwrite(n, b, 10, 1 << 30)); E(lseek(n, 100, SEEK_SET)); E(lseek(n, 0, SEEK_END)); E(ftruncate(n, 0)); E(fsync(n)); E(write(n, 0, 0));
  struct pollfd p = {n, POLLIN | POLLOUT, 0}; E(poll(&p, 1, 0)); printf("revents %x\n", p.revents);
  E(mmap(0, 4096, PROT_READ, MAP_PRIVATE, n, 0) == MAP_FAILED ? -1 : 0);
  memset(b, 'a', sizeof b); E(read(z, b, sizeof b)); int nz = 0; for (size_t i = 0; i < sizeof b; i++) nz += b[i] != 0; printf("nonzero %d\n", nz);
  E(write(z, b, 100)); E(pread(z, b, 100, 1000000)); E(lseek(z, 77, SEEK_SET));
  char *m = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE, z, 0); E(m == MAP_FAILED ? -1 : 0); if (m != MAP_FAILED) { printf("zmap %d %d\n", m[0], m[8191]); m[1] = 1; munmap(m, 8192); }
  char *ms = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, z, 0); E(ms == MAP_FAILED ? -1 : 0); if (ms != MAP_FAILED) munmap(ms, 4096);
  E(read(u, b, 4096)); char c[4096]; read(u, c, 4096); printf("random differs %d\n", memcmp(b, c, 4096) != 0); E(write(u, b, 1)); E(lseek(u, 0, SEEK_SET));
  E(write(f, b, 10)); E(read(f, b, 4)); E(fsync(f));
  FILE *ff = fopen("/dev/full", "w"); fputs("x", ff); E(fflush(ff)); printf("ferror %d\n", ferror(ff) != 0); fclose(ff);
  FILE *nf = fopen("/dev/null", "r"); E(fgetc(nf)); printf("feof %d\n", feof(nf) != 0); fclose(nf);
  E(open("/dev/null", O_RDONLY | O_DIRECTORY)); E(open("/dev/null", O_CREAT | O_EXCL | O_WRONLY, 0600)); E(unlink("/dev/null") == 0 ? 1 : 0);
  int tr = open("/dev/null", O_WRONLY | O_TRUNC | O_APPEND); E(tr < 0 ? -1 : 0); close(tr);
  // The same from four threads at once.
  int zz[4]; pthread_t t[4]; int bad = 0; for (int i = 0; i < 4; i++) { zz[i] = z; pthread_create(&t[i], 0, reader, &zz[i]); }
  for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); bad += r != 0; } printf("threads bad %d\n", bad);
  // Listing /dev names each.
  const char *want[] = {"null", "zero", "urandom", "random", "full", "tty", "ptmx", "shm", "stdin", "stdout", "stderr", "fd", "pts"};
  DIR *d = opendir("/dev"); struct dirent *e; unsigned got = 0; while ((e = readdir(d))) for (int i = 0; i < 13; i++) if (!strcmp(e->d_name, want[i])) got |= 1u << i; closedir(d); printf("dev lists %x\n", got);
  // /dev/stdin, /dev/fd/N and friends name the descriptors.
  int pp[2]; pipe(pp); int keep = dup(0); dup2(pp[0], 0); write(pp[1], "through", 7);
  int si = open("/dev/stdin", O_RDONLY); E(si < 0 ? -1 : 0); E(read(si, b, 7)); printf("%.7s\n", b); close(si);
  write(pp[1], "again!!", 7); int fd0 = open("/dev/fd/0", O_RDONLY); E(fd0 < 0 ? -1 : 0); E(read(fd0, b, 7)); printf("%.7s\n", b); close(fd0);
  FILE *sf = fopen("/dev/stdin", "r"); E(sf ? 0 : -1); write(pp[1], "line\n", 5); if (sf) { fgets(b, sizeof b, sf); printf("got %s", b); fclose(sf); }
  struct stat s1, s2; fstat(0, &s1); E(stat("/dev/stdin", &s2)); printf("same %d fifo %d\n", s1.st_ino == s2.st_ino, S_ISFIFO(s2.st_mode));
  E(lstat("/dev/stdin", &s2)); printf("link %d\n", S_ISLNK(s2.st_mode)); E(stat("/dev/fd/0", &s2)); E(stat("/dev/fd/99", &s2)); E(open("/dev/fd/99", O_RDONLY)); E(open("/dev/fd/-1", O_RDONLY)); E(open("/dev/fd/abc", O_RDONLY));
  dup2(keep, 0); close(keep);
  int op[2], keep1; pipe(op); fflush(stdout); keep1 = dup(1); dup2(op[1], 1);
  int so = open("/dev/stdout", O_WRONLY | O_APPEND); ssize_t sn = write(so, "via stdout", 10); close(so); dup2(keep1, 1); close(keep1);
  printf("stdout %d %zd %zd %.10s\n", so >= 0, sn, read(op[0], b, 20), b);
  snprintf(b, 64, "/dev/fd/%d", op[1]); so = open(b, O_WRONLY); printf("fd pipe %d %zd\n", so >= 0, write(so, "z", 1)); close(so); close(op[0]); close(op[1]);
  int w = open("w.txt", O_RDWR | O_CREAT | O_TRUNC, 0600); write(w, "0123456789", 10); snprintf(b, 64, "/dev/fd/%d", w); int w2 = open(b, O_RDONLY); E(read(w2, b, 4)); printf("fresh %.4s pos %ld\n", b, (long)lseek(w, 0, SEEK_CUR)); close(w2);
  snprintf(b, 64, "/dev/fd/%d", w); w2 = open(b, O_WRONLY | O_TRUNC); struct stat s3; fstat(w, &s3); printf("trunc size %lld\n", (long long)s3.st_size); close(w2); close(w); unlink("w.txt");
  // Shared memory: a name under /dev/shm is a file.
  int sh = shm_open("/rc_shm", O_CREAT | O_EXCL | O_RDWR, 0600); E(sh < 0 ? -1 : 0); E(shm_open("/rc_shm", O_CREAT | O_EXCL | O_RDWR, 0600)); E(ftruncate(sh, 8192));
  char *s = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, sh, 0); strcpy(s + 4096, "shared");
  int sh2 = open("/dev/shm/rc_shm", O_RDONLY); E(sh2 < 0 ? -1 : 0); E(pread(sh2, b, 6, 4096)); printf("%.6s\n", b);
  E(stat("/dev/shm/rc_shm", &s3)); printf("reg %d size %lld\n", S_ISREG(s3.st_mode), (long long)s3.st_size);
  d = opendir("/dev/shm"); int seen = 0; while ((e = readdir(d))) seen += !strcmp(e->d_name, "rc_shm"); closedir(d); printf("listed %d\n", seen);
  E(shm_unlink("/rc_shm")); E(shm_unlink("/rc_shm")); printf("still mapped %s\n", s + 4096);
  E(open("/dev/shm/rc_shm", O_RDONLY)); E(mkdir("/dev/shm/dir", 0700)); E(rmdir("/dev/shm/dir"));
  int fx = open("/dev/shm/plain", O_CREAT | O_WRONLY, 0600); E(write(fx, "abc", 3)); close(fx); E(rename("/dev/shm/plain", "/dev/shm/other")); E(unlink("/dev/shm/other"));
  // A pseudo terminal.
  int pm = posix_openpt(O_RDWR | O_NOCTTY); E(pm < 0 ? -1 : 0); E(grantpt(pm)); E(unlockpt(pm)); char *nm = ptsname(pm); printf("pts name %d\n", nm && !strncmp(nm, "/dev/pts/", 9));
  int ps = open(nm, O_RDWR | O_NOCTTY); E(ps < 0 ? -1 : 0); printf("isatty %d %d\n", isatty(pm), isatty(ps));
  E(write(pm, "hi\n", 3)); E(read(ps, b, 100)); printf("%.3s", b); E(write(ps, "yo\n", 3));
  int got2 = 0; while (got2 < 8) { int r = read(pm, b + got2, sizeof b - got2); if (r <= 0) break; got2 += r; } printf("master %d [", got2); for (int i = 0; i < got2; i++) printf(b[i] >= 32 ? "%c" : "<%d>", b[i]); puts("]");
  close(ps); E(read(pm, b, 10)); close(pm);
  return 0;
}
