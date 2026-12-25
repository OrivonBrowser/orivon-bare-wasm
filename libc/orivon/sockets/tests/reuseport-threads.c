// Two threads listen on one named port at once, each with SO_REUSEPORT, as a server with a loop for each thread does.
#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static struct sockaddr_in at = { .sin_family = AF_INET };

static void *serve(void *result) {
  int fd = socket(AF_INET, SOCK_STREAM, 0), on = 1;
  setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &on, sizeof on);
  int bound = bind(fd, (struct sockaddr *)&at, sizeof at);
  *(int *)result = bound == 0 && listen(fd, 16) == 0;
  return 0;
}

int main(void) {
  at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t length = sizeof at;
  int probe = socket(AF_INET, SOCK_STREAM, 0);
  bind(probe, (struct sockaddr *)&at, sizeof at);
  getsockname(probe, (struct sockaddr *)&at, &length);
  close(probe);
  for (int round = 0; round < 3; round++) {
    pthread_t threads[2];
    int listening[2] = { 0, 0 };
    at.sin_port = htons(ntohs(at.sin_port) + 1);
    for (int i = 0; i < 2; i++) pthread_create(&threads[i], 0, serve, &listening[i]);
    for (int i = 0; i < 2; i++) pthread_join(threads[i], 0);
    printf("round %d listening %d %d\n", round, listening[0], listening[1]);
  }
  return 0;
}
