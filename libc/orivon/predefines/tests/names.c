// The names a program asks to learn that it is on Linux, asked before the first include.
#if defined(__linux__) && defined(__linux) && defined(__unix__) && defined(__unix)
static const char reserved[] = "yes";
#else
static const char reserved[] = "no";
#endif
#if defined(linux) && defined(unix)
static const char plain[] = "yes";
#else
static const char plain[] = "no";
#endif
#include <stdio.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>

int main(void) {
    printf("__linux__ __linux __unix__ __unix: %s\n", reserved);
    printf("linux unix: %s\n", plain);
    return 0;
}
