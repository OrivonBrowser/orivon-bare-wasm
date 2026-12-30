// The server of httpd.h as a program: httpd threads|epoll|fork <port>.
#include "httpd.h"
int main (int argc, char **argv) {
  if (argc < 3) return 64;
  signal(SIGPIPE, SIG_IGN);
  int s = listen_on(atoi(argv[2]), 0);
  if (s < 0) { perror("listen"); return 1; }
  fprintf(stderr, "listening %s\n", argv[2]);
  if (!strcmp(argv[1], "threads")) serve_threads(s);
  else if (!strcmp(argv[1], "epoll")) serve_epoll(s);
#ifdef HTTPD_FORK
  else if (!strcmp(argv[1], "fork")) serve_forks(s);
#endif
  return 1;
}
