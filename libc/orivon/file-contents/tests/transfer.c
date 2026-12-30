// copy_file_range, sendfile, splice, tee and vmsplice between files, pipes, sockets and terminals.
// covers: f:copy_file_range f:sendfile f:splice f:tee f:vmsplice
#include "t.h"
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <netinet/in.h>
#include <arpa/inet.h>

enum { FILE_, PIPE_, SOCK_, NKIND };
static const char *names[] = {"file", "pipe", "sock"};
// Gives a source end holding "0123456789" and a sink end whose bytes can be read back.
static void source(int k, int *rd) {
  if (k == FILE_) { put("src", "0123456789"); *rd = open("src", O_RDONLY); return; }
  int p[2];
  if (k == PIPE_) pipe(p); else socketpair(AF_UNIX, SOCK_STREAM, 0, p);
  write(p[1], "0123456789", 10);
  close(p[1]);
  *rd = p[0];
}
static void sink(int k, int *wr, int *back) {
  if (k == FILE_) { *wr = open("dst", O_WRONLY | O_CREAT | O_TRUNC, 0644); *back = open("dst", O_RDONLY); return; }
  int p[2];
  if (k == PIPE_) { pipe(p); *wr = p[1]; *back = p[0]; } else { socketpair(AF_UNIX, SOCK_STREAM, 0, p); *wr = p[0]; *back = p[1]; }
}
static void report(int back, ssize_t r) {
  char b[32] = {0};
  int e = errno;
  if (r < 0) { printf("%s\n", en(e)); return; }
  ssize_t n = read(back, b, r ? r : 1);
  printf("%zd '%.*s'\n", r, r ? (int)(n > 0 ? n : 0) : 0, b);
}

int main(void) {
  for (int a = 0; a < NKIND; a++)
    for (int z = 0; z < NKIND; z++)
      for (int call = 0; call < 3; call++) {
        int rd, wr, back;
        source(a, &rd); sink(z, &wr, &back);
        const char *n = call == 0 ? "copy_file_range" : call == 1 ? "sendfile" : "splice";
        errno = 0;
        ssize_t r = call == 0 ? copy_file_range(rd, NULL, wr, NULL, 4, 0) : call == 1 ? sendfile(wr, rd, NULL, 4) : splice(rd, NULL, wr, NULL, 4, 0);
        printf("%s %s>%s ", n, names[a], names[z]);
        report(back, r);
        close(rd); close(wr); close(back);
      }
  // Offsets given by pointer move the pointer, not the file's offset.
  put("src", "0123456789");
  int rd = open("src", O_RDONLY), wr = open("dst", O_RDWR | O_CREAT | O_TRUNC, 0644);
  off_t in = 2, out = 3;
  CK("cfr offsets", copy_file_range(rd, &in, wr, &out, 4, 0));
  printf("  in %lld out %lld offset %lld %lld\n", (long long)in, (long long)out, (long long)lseek(rd, 0, SEEK_CUR), (long long)lseek(wr, 0, SEEK_CUR));
  char b[64] = {0};
  CK("  dst", pread(wr, b, 20, 0)); printf("  %d %d %d %c%c%c%c\n", b[0], b[1], b[2], b[3], b[4], b[5], b[6]);
  CK("cfr at end", (in = 10, copy_file_range(rd, &in, wr, NULL, 4, 0)));
  CK("cfr past end", (in = 100, copy_file_range(rd, &in, wr, NULL, 4, 0)));
  CK("cfr huge", (in = 0, out = 0, copy_file_range(rd, &in, wr, &out, (size_t)1 << 40, 0)));
  CK("cfr 0", copy_file_range(rd, NULL, wr, NULL, 0, 0));
  CK("cfr bad flag", copy_file_range(rd, NULL, wr, NULL, 1, 1));
  CK("cfr to read only", copy_file_range(rd, NULL, rd, NULL, 1, 0));
  CK("cfr bad fd", copy_file_range(99, NULL, wr, NULL, 1, 0));
  CK("cfr to append", copy_file_range(rd, NULL, open("dst", O_WRONLY | O_APPEND), NULL, 1, 0));
  int self = open("dst", O_RDWR);
  CK("cfr same file apart", (in = 0, out = 100, copy_file_range(self, &in, self, &out, 4, 0)));
  CK("cfr same file overlapping", (in = 0, out = 2, copy_file_range(self, &in, self, &out, 4, 0)));
  CK("cfr negative", (in = -1, copy_file_range(rd, &in, wr, NULL, 1, 0)));
  mkdir("d", 0755);
  CK("cfr from folder", copy_file_range(open("d", O_RDONLY), NULL, wr, NULL, 1, 0));
  lseek(rd, 0, SEEK_SET);
  ftruncate(wr, 0); lseek(wr, 0, SEEK_SET);
  off_t o = 5;
  CK("sendfile offset", sendfile(wr, rd, &o, 3));
  printf("  off %lld fd %lld\n", (long long)o, (long long)lseek(rd, 0, SEEK_CUR));
  CK("sendfile no offset moves", sendfile(wr, rd, NULL, 2));
  CK("  fd", lseek(rd, 0, SEEK_CUR));
  CK("sendfile more than left", sendfile(wr, rd, NULL, 1000));
  CK("sendfile at end", sendfile(wr, rd, NULL, 1000));
  CK("sendfile to append", sendfile(open("dst", O_WRONLY | O_APPEND), rd, (o = 0, &o), 1));
  CK("sendfile to read only", sendfile(rd, rd, (o = 0, &o), 1));
  CK("sendfile bad", sendfile(99, rd, NULL, 1));
  CK("sendfile bad in", sendfile(wr, 99, NULL, 1));
  CK("sendfile negative", (o = -1, sendfile(wr, rd, &o, 1)));
  int p[2], q[2];
  pipe(p); pipe(q);
  CK("splice offset on a pipe", (o = 0, splice(p[0], &o, wr, NULL, 1, 0)));
  write(p[1], "abcdef", 6);
  CK("splice to file at offset", (o = 20, splice(p[0], NULL, wr, &o, 3, 0)));
  printf("  off %lld\n", (long long)o);
  CK("splice from file at offset", (o = 7, splice(rd, &o, p[1], NULL, 3, 0)));
  CK("  read it", read(p[0], b, 20)); printf("  %.6s\n", b);
  CK("splice empty pipe nonblock", splice(p[0], NULL, q[1], NULL, 4, SPLICE_F_NONBLOCK));
  CK("splice same pipe", splice(p[0], NULL, p[1], NULL, 4, 0));
  CK("splice two files", splice(rd, NULL, wr, NULL, 4, 0));
  CK("splice bad flag", splice(p[0], NULL, q[1], NULL, 4, 0x100));
  // tee keeps what it copies.
  write(p[1], "teedata", 7);
  CK("tee", tee(p[0], q[1], 100, 0));
  memset(b, 0, sizeof b);
  read(q[0], b, 20); printf("  copy %s\n", b);
  memset(b, 0, sizeof b);
  read(p[0], b, 20); printf("  original %s\n", b);
  CK("tee empty nonblock", tee(p[0], q[1], 10, SPLICE_F_NONBLOCK));
  CK("tee a file", tee(rd, q[1], 10, 0));
  CK("tee same pipe", tee(p[0], p[1], 10, 0));
  struct iovec v[2] = {{"vm", 2}, {"splice", 6}};
  CK("vmsplice", vmsplice(p[1], v, 2, 0));
  memset(b, 0, sizeof b);
  read(p[0], b, 20); printf("  %s\n", b);
  write(p[1], "back", 4);
  char x[8] = {0};
  struct iovec rv = {x, 4};
  CK("vmsplice from the read end", vmsplice(p[0], &rv, 1, 0)); printf("  %s\n", x);
  CK("vmsplice a file", vmsplice(wr, v, 1, 0));
  CK("vmsplice bad", vmsplice(99, v, 1, 0));
  return 0;
}
