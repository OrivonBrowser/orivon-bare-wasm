// A stand-in for ffmpeg and ffprobe inside the sandbox: hands its command line to relay.mjs on this computer, which runs the real program
// on the same files, and gives back what that wrote and how it ended. Only a test's fixtures and its checks go through it.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void all(int fd, const char *bytes, size_t length) {
  while (length > 0) {
    ssize_t n = write(fd, bytes, length);
    if (n <= 0) exit(125);
    bytes += n, length -= (size_t) n;
  }
}

int main(int argc, char **argv) {
  const char *port = getenv("FFMPEG_RELAY");
  struct sockaddr_in to = {0};
  int s = socket(AF_INET, SOCK_STREAM, 0);
  to.sin_family = AF_INET, to.sin_port = htons((unsigned short) atoi(port ? port : "0")), to.sin_addr.s_addr = inet_addr("127.0.0.1");
  fprintf(stderr, "STAND-IN: %s\n", argv[0]);
  if (connect(s, (struct sockaddr *) &to, sizeof to) != 0) return 126;
  const char *name = strrchr(argv[0], '/');
  name = name ? name + 1 : argv[0];
  all(s, name, strlen(name) + 1);
  for (int i = 1; i < argc; i++) all(s, argv[i], strlen(argv[i]) + 1);
  shutdown(s, SHUT_WR);
  FILE *reply = fdopen(s, "r");
  int status;
  size_t out, err;
  if (fscanf(reply, "%d %zu %zu", &status, &out, &err) != 3 || fgetc(reply) != '\n') return 125;
  for (size_t i = 0; i < out + err; i++) {
    int c = fgetc(reply);
    if (c == EOF) return 125;
    fputc(c, i < out ? stdout : stderr);
  }
  fflush(stdout);
  return status;
}
