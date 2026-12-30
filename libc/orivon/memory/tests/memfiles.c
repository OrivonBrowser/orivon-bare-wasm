// build: fork
// limit: 120
// covers: f:memfd_create f:mmap f:sendmsg f:recvmsg f:fork
// Hundreds of memory files that one process fills, unmaps and closes while another holds them by a descriptor it was sent, as a
// program with windows and its display do: each is there, whole, when the other maps it. Then one file mapped by both at once.
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define FILES 700
#define SIZE ((size_t)256 << 10)
#define RW (PROT_READ | PROT_WRITE)

static int give(int to, int fd) {
  char byte = 1, room[CMSG_SPACE(sizeof(int))] = { 0 };
  struct iovec one = { &byte, 1 };
  struct msghdr m = { .msg_iov = &one, .msg_iovlen = 1, .msg_control = room, .msg_controllen = sizeof room };
  struct cmsghdr *c = CMSG_FIRSTHDR(&m);
  c->cmsg_level = SOL_SOCKET; c->cmsg_type = SCM_RIGHTS; c->cmsg_len = CMSG_LEN(sizeof fd);
  memcpy(CMSG_DATA(c), &fd, sizeof fd);
  return sendmsg(to, &m, 0) == 1 ? 0 : -1;
}
static int get(int from) {
  char byte, room[CMSG_SPACE(sizeof(int))];
  struct iovec one = { &byte, 1 };
  struct msghdr m = { .msg_iov = &one, .msg_iovlen = 1, .msg_control = room, .msg_controllen = sizeof room };
  int fd = -1;
  if (recvmsg(from, &m, 0) != 1 || !CMSG_FIRSTHDR(&m)) return -1;
  memcpy(&fd, CMSG_DATA(CMSG_FIRSTHDR(&m)), sizeof fd);
  return fd;
}

static int holder(int from) {
  static int held[FILES];
  int lost = 0, wrong = 0, left = 0;
  char go;
  for (int i = 0; i < FILES; i++) if ((held[i] = get(from)) < 0) lost++;
  for (int i = 0; i < FILES; i++) {
    if (held[i] < 0) continue;
    unsigned char *p = mmap(0, SIZE, RW, MAP_SHARED, held[i], 0);
    if (p == MAP_FAILED) { lost++; continue; }
    if (p[0] != i % 251 || p[SIZE / 2] != 7 || p[SIZE - 1] != i / 251) wrong++;
    p[1] = 9;
    munmap(p, SIZE);
    unsigned char two[2] = { 0 };
    if (pread(held[i], two, 2, 0) != 2 || two[0] != i % 251 || two[1] != 9) left++;
    close(held[i]);
  }
  int fd = get(from);
  printf("held by the other process: %d lost, %d wrong, %d not kept\n", lost, wrong, left);
  volatile unsigned char *p = mmap(0, SIZE, RW, MAP_SHARED, fd, 0);
  if (p == MAP_FAILED) return 1;
  printf("mapped by both: %d\n", p[5]);
  p[6] = 78;
  write(from, "x", 1);
  if (read(from, &go, 1) != 1) return 2;
  printf("and written after: %d\n", p[7]);
  fflush(stdout);
  return 0;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int ends[2];
  if (socketpair(AF_UNIX, SOCK_STREAM, 0, ends)) return 2;
  // As many descriptors as the other holds.
  pid_t child = fork();
  if (!child) { close(ends[0]); _exit(holder(ends[1])); }
  close(ends[1]);
  int failed = 0;
  for (int i = 0; i < FILES; i++) {
    int fd = memfd_create("one", MFD_CLOEXEC);
    unsigned char *p = fd < 0 || ftruncate(fd, SIZE) ? MAP_FAILED : mmap(0, SIZE, RW, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) { if (!failed++) printf("file %d: %s\n", i, strerror(errno)); }
    else { p[0] = i % 251; p[SIZE / 2] = 7; p[SIZE - 1] = i / 251; munmap(p, SIZE); }
    if (give(ends[0], fd)) failed++;
    close(fd);
  }
  printf("made, unmapped and closed: %d failed\n", failed);
  int fd = memfd_create("both", 0);
  if (ftruncate(fd, SIZE)) return 3;
  volatile unsigned char *p = mmap(0, SIZE, RW, MAP_SHARED, fd, 0);
  p[5] = 77;
  give(ends[0], fd);
  char go;
  if (read(ends[0], &go, 1) != 1) return 4;
  printf("the other's write: %d\n", p[6]);
  p[7] = 79;
  write(ends[0], "x", 1);
  int status;
  waitpid(child, &status, 0);
  printf("the other ended: %d\n", status);
}
