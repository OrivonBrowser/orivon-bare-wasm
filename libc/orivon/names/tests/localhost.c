// What a program that looks up localhost gets for IPv4: the loopback's one address, whatever /etc/hosts holds besides.
#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <sys/socket.h>

int main(void) {
  struct addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM }, *list, *a;
  int error = getaddrinfo("localhost", "80", &hints, &list);
  if (error) { printf("getaddrinfo: %d\n", error); return 1; }
  for (a = list; a; a = a->ai_next) {
    char text[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &((struct sockaddr_in *)a->ai_addr)->sin_addr, text, sizeof text);
    printf("%s\n", text);
  }
  freeaddrinfo(list);
  return 0;
}
