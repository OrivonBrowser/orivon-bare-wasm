// Each option of one level on each kind of socket, held to Linux's answers (probe.h).
// limit: 200
// covers: o:TCP_NODELAY o:TCP_MAXSEG o:TCP_CORK o:TCP_KEEPIDLE o:TCP_KEEPINTVL o:TCP_KEEPCNT o:TCP_LINGER2 o:TCP_DEFER_ACCEPT
// covers: o:TCP_WINDOW_CLAMP o:TCP_QUICKACK o:TCP_THIN_LINEAR_TIMEOUTS o:TCP_THIN_DUPACK o:TCP_USER_TIMEOUT o:TCP_REPAIR o:TCP_FASTOPEN
// covers: o:TCP_NOTSENT_LOWAT o:TCP_SAVE_SYN o:TCP_FASTOPEN_CONNECT o:TCP_FASTOPEN_NO_COOKIE o:TCP_INQ o:TCP_CM_INQ o:TCP_TX_DELAY
#include "probe.h"
#ifndef TCP_NODELAY
#define TCP_NODELAY 1
#endif
#ifndef TCP_MAXSEG
#define TCP_MAXSEG 2
#endif
#ifndef TCP_CORK
#define TCP_CORK 3
#endif
#ifndef TCP_KEEPIDLE
#define TCP_KEEPIDLE 4
#endif
#ifndef TCP_KEEPINTVL
#define TCP_KEEPINTVL 5
#endif
#ifndef TCP_KEEPCNT
#define TCP_KEEPCNT 6
#endif
#ifndef TCP_LINGER2
#define TCP_LINGER2 8
#endif
#ifndef TCP_DEFER_ACCEPT
#define TCP_DEFER_ACCEPT 9
#endif
#ifndef TCP_WINDOW_CLAMP
#define TCP_WINDOW_CLAMP 10
#endif
#ifndef TCP_QUICKACK
#define TCP_QUICKACK 12
#endif
#ifndef TCP_THIN_LINEAR_TIMEOUTS
#define TCP_THIN_LINEAR_TIMEOUTS 16
#endif
#ifndef TCP_THIN_DUPACK
#define TCP_THIN_DUPACK 17
#endif
#ifndef TCP_USER_TIMEOUT
#define TCP_USER_TIMEOUT 18
#endif
#ifndef TCP_REPAIR
#define TCP_REPAIR 19
#endif
#ifndef TCP_FASTOPEN
#define TCP_FASTOPEN 23
#endif
#ifndef TCP_NOTSENT_LOWAT
#define TCP_NOTSENT_LOWAT 25
#endif
#ifndef TCP_SAVE_SYN
#define TCP_SAVE_SYN 27
#endif
#ifndef TCP_FASTOPEN_CONNECT
#define TCP_FASTOPEN_CONNECT 30
#endif
#ifndef TCP_FASTOPEN_NO_COOKIE
#define TCP_FASTOPEN_NO_COOKIE 34
#endif
#ifndef TCP_INQ
#define TCP_INQ 36
#endif
#ifndef TCP_CM_INQ
#define TCP_CM_INQ 36
#endif
#ifndef TCP_TX_DELAY
#define TCP_TX_DELAY 37
#endif
static const struct { const char *n; int o; } T[] = {
  {"TCP_NODELAY", TCP_NODELAY},
  {"TCP_MAXSEG", TCP_MAXSEG},
  {"TCP_CORK", TCP_CORK},
  {"TCP_KEEPIDLE", TCP_KEEPIDLE},
  {"TCP_KEEPINTVL", TCP_KEEPINTVL},
  {"TCP_KEEPCNT", TCP_KEEPCNT},
  {"TCP_LINGER2", TCP_LINGER2},
  {"TCP_DEFER_ACCEPT", TCP_DEFER_ACCEPT},
  {"TCP_WINDOW_CLAMP", TCP_WINDOW_CLAMP},
  {"TCP_QUICKACK", TCP_QUICKACK},
  {"TCP_THIN_LINEAR_TIMEOUTS", TCP_THIN_LINEAR_TIMEOUTS},
  {"TCP_THIN_DUPACK", TCP_THIN_DUPACK},
  {"TCP_USER_TIMEOUT", TCP_USER_TIMEOUT},
  {"TCP_REPAIR", TCP_REPAIR},
  {"TCP_FASTOPEN", TCP_FASTOPEN},
  {"TCP_NOTSENT_LOWAT", TCP_NOTSENT_LOWAT},
  {"TCP_SAVE_SYN", TCP_SAVE_SYN},
  {"TCP_FASTOPEN_CONNECT", TCP_FASTOPEN_CONNECT},
  {"TCP_FASTOPEN_NO_COOKIE", TCP_FASTOPEN_NO_COOKIE},
  {"TCP_INQ", TCP_INQ},
  {"TCP_CM_INQ", TCP_CM_INQ},
  {"TCP_TX_DELAY", TCP_TX_DELAY},
};
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
    probe(T[i].n, IPPROTO_TCP, T[i].o, T4, 0);
    probe(T[i].n, IPPROTO_TCP, T[i].o, T6, 0);
    probe(T[i].n, IPPROTO_TCP, T[i].o, U4, 0);
    probe(T[i].n, IPPROTO_TCP, T[i].o, UX, 0);
  }
  return 0;
}
