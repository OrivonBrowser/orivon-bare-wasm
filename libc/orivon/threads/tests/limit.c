// The most threads a program may have at once, and what the next one answers.
// limit: 150
// linux: no, the table's sentence is 512 threads for one program and those it starts, and fewer where the tab has no room for so many
// covers: w:thread-spawn w:thread_spawn_v2
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
static volatile int go;
static void *stay(void *a) { while (!go) usleep(20000); return 0; }
static void *quick(void *a) { return 0; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(140); static pthread_t t[600]; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 65536);
  int n = 0, e = 0; while (n < 600) { e = pthread_create(&t[n], &a, stay, 0); if (e) break; n++; }
  printf("with main %s, then %s\n", n + 1 >= 300 && n + 1 <= 512 ? "300 to 512" : "another number", e == EAGAIN ? "EAGAIN" : e ? "another error" : "no error");
  e = pthread_create(&t[n], &a, stay, 0); printf("again %s\n", e == EAGAIN ? "EAGAIN" : "not EAGAIN"); if (!e) n++;
  go = 1; for (int i = 0; i < n; i++) pthread_join(t[i], 0);
  pthread_t x; e = pthread_create(&x, &a, quick, 0); printf("after they end %d\n", e); if (!e) pthread_join(x, 0);
  go = 0; int m = 0; while (m < 600 && !pthread_create(&t[m], &a, stay, 0)) m++; printf("a second time as many %d\n", m >= n - 8 && m <= n + 8); go = 1; for (int i = 0; i < m; i++) pthread_join(t[i], 0);
  return 0;
}
