// build: eh
// limit: 60
// The same shape as cancel-mmap.c: a call that holds a lock of the library across a cancellation point. Whether the
// pending cancellation is acted on inside the call or after it, the next caller of the same function goes through.
// covers: f:fopen f:newlocale
#include <fcntl.h>
#include <locale.h>
#include <netdb.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static FILE *file;

static void stream(void) { fputs("x", file); fflush(file); }
static void stream_read(void) { FILE *f = fopen("cancel-locks.data", "r"); char line[64]; if (f) { fgets(line, sizeof line, f); fclose(f); } }
static void seek(void) { fputs("y", file); fseek(file, 0, SEEK_SET); }
static void flush_all(void) { fflush(0); }
static void zone(void) { time_t now = 1000000; struct tm tm; setenv("TZ", "UTC0", 1); tzset(); localtime_r(&now, &tm); }
static void locales(void) { locale_t l = newlocale(LC_ALL_MASK, "C.UTF-8", 0); if (l) freelocale(l); setlocale(LC_ALL, "C"); }
static void hosts(void) { struct addrinfo *a; if (!getaddrinfo("localhost", 0, 0, &a)) freeaddrinfo(a); }
static void heap(void) { char *volatile p = malloc(1 << 20); free(p); }

static const struct { const char *name; void (*step)(void); } kinds[] = {
  {"fflush", stream}, {"fgets", stream_read}, {"fseek", seek}, {"fflush all", flush_all}, {"tzset", zone},
  {"locale", locales}, {"getaddrinfo", hosts}, {"malloc", heap},
};

static void *cancelled(void *arg) {
  pthread_cancel(pthread_self());
  kinds[(long)arg].step();
  pthread_testcancel();
  return 0;
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  file = fopen("cancel-locks.data", "w+");
  for (long k = 0; k < (long)(sizeof kinds / sizeof *kinds); k++) {
    pthread_t t;
    void *result;
    pthread_create(&t, 0, cancelled, (void *)k);
    pthread_join(t, &result);
    alarm(5);
    kinds[k].step();
    alarm(0);
    printf("%s: %s, and works after it\n", kinds[k].name, result == PTHREAD_CANCELED ? "cancelled" : "not cancelled");
  }
  unlink("cancel-locks.data");
  return 0;
}
