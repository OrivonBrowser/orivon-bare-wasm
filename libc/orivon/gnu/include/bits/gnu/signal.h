/* What glibc's <signal.h> has beyond musl's. */
#if defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
#define SA_INTERRUPT 0x20000000
#define SA_STACK SA_ONSTACK
#define SIGCLD SIGCHLD
typedef union sigval sigval_t;
/* BSD's masks: one bit a signal, the first 32 of them. */
#define sigmask(sig) ((int)(1u << ((sig) - 1)))
int sigblock(int) __attribute__((__deprecated__));
int sigsetmask(int) __attribute__((__deprecated__));
int siggetmask(void) __attribute__((__deprecated__));
void (*ssignal(int, void (*)(int)))(int);
int gsignal(int);
#endif
#ifdef _GNU_SOURCE
void (*sysv_signal(int, void (*)(int)))(int);
#endif
