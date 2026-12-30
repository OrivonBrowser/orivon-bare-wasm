// Every other function the C library calls back, declared with another type than the one it is passed as.
// covers: f:fwrite f:scandir f:tfind f:timer_create f:timer_settime
#include <ftw.h>
#include <pthread.h>
#include <search.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>
#include <semaphore.h>
#include <signal.h>
#include <time.h>

static int number(const int *a, const int *b) { return *a - *b; }
/* A comparison that declares a third parameter it never reads, and one that answers long long. */
static int three(const int *a, const int *b, void *unused) { return *a - *b; }
static long long wide(const int *a, const int *b) { return *a - *b; }
typedef int (*compare)(const void *, const void *);

static void sorted(const char *name, compare by) {
  int list[] = {5, 3, 9, 1, 7, 2}, key = 7;
  qsort(list, 6, sizeof *list, by);
  int *found = bsearch(&key, list, 6, sizeof *list, by);
  printf("%s: %d %d %d %d %d %d, found %d\n", name, list[0], list[1], list[2], list[3], list[4], list[5], found ? *found : -1);
}

static int values[] = {4, 2, 8, 6};
static int walked, destroyed;
static int saw() { walked++; return 3; }
static int drop(void *key, int unused) { destroyed++; return 0; }

static void trees(compare by) {
  void *root = 0;
  for (int i = 0; i < 4; i++) tsearch(&values[i], &root, by);
  int key = 8;
  printf("tfind: %d\n", tfind(&key, &root, by) != 0);
  twalk(root, (void (*)(const void *, VISIT, int))saw);
  printf("twalk visits: %d\n", walked > 0);
  tdelete(&key, &root, by);
  printf("after tdelete: %d\n", tfind(&key, &root, by) != 0);
  tdestroy(root, (void (*)(void *))drop);
  printf("tdestroy: %d\n", destroyed);
  size_t count = 4;
  int missing = 5, list[8] = {4, 2, 8, 6};
  lsearch(&missing, list, &count, sizeof *list, by);
  printf("lsearch: %d, lfind: %d\n", (int)count, lfind(&missing, list, &count, sizeof *list, by) != 0);
}

static pthread_once_t once = PTHREAD_ONCE_INIT;
static int onced, dropped, cleaned;
static int set_up() { return ++onced; }
static int let_go(void *value) { dropped++; return 0; }
static int clean(void *value) { cleaned++; return 0; }
static pthread_key_t key;

static int gives_int(void *given) {
  pthread_setspecific(key, &once);
  pthread_cleanup_push((void (*)(void *))clean, 0);
  pthread_exit((void *)3);
  pthread_cleanup_pop(0);
  return 0;
}
static void gives_nothing(void *given) { *(int *)given = 1; }
static int popped(void) {
  pthread_cleanup_push((void (*)(void *))clean, 0);
  pthread_cleanup_pop(1);
  return cleaned;
}

static void threads(void) {
  pthread_once(&once, (void (*)(void))set_up);
  pthread_once(&once, (void (*)(void))set_up);
  printf("pthread_once: %d\n", onced);
  pthread_key_create(&key, (void (*)(void *))let_go);
  pthread_t thread;
  void *result;
  pthread_create(&thread, 0, (void *(*)(void *))gives_int, 0);
  pthread_join(thread, &result);
  printf("thread: %ld, destructor %d, cleanup %d\n", (long)result, dropped, cleaned);
  printf("cleanup popped: %d\n", popped());
  int ran = 0;
  pthread_create(&thread, 0, (void *(*)(void *))gives_nothing, &ran);
  pthread_join(thread, 0);
  printf("void thread: %d\n", ran);
}

static int files;
static int count_path(const char *path) { files++; return 0; }
static void files_and_folders(void) {
  mkdir("tree", 0700);
  close(open("tree/a", O_CREAT | O_WRONLY, 0600));
  int answer = nftw("tree", (int (*)(const char *, const struct stat *, int, struct FTW *))count_path, 4, 0);
  printf("nftw: %d %d\n", answer, files);
  files = 0;
  answer = ftw("tree", (int (*)(const char *, const struct stat *, int))count_path, 4);
  printf("ftw: %d %d\n", answer, files);
  unlink("tree/a");
  rmdir("tree");
}

static int semaphored;
static sem_t done;
static void notified() { semaphored = 1; sem_post(&done); }
static int picks() { return 1; }
static ssize_t taken(void *cookie) { return 4; }
static void shut() { puts("fopencookie closed"); }

static void others(void) {
  sem_init(&done, 0, 0);
  struct sigevent event = {0};
  event.sigev_notify = SIGEV_THREAD;
  event.sigev_notify_function = (void (*)(union sigval))notified;
  timer_t timer;
  struct itimerspec soon = {.it_value = {0, 1000000}};
  if (timer_create(CLOCK_MONOTONIC, &event, &timer) || timer_settime(timer, 0, &soon, 0)) exit(1);
  sem_wait(&done);
  printf("timer thread: %d\n", semaphored);
  struct dirent **names;
  printf("scandir: %d\n", scandir(".", &names, (int (*)(const struct dirent *))picks, alphasort) > 1);
  cookie_io_functions_t io = {.write = (cookie_write_function_t *)taken, .close = (cookie_close_function_t *)shut};
  FILE *stream = fopencookie(0, "w", io);
  setvbuf(stream, 0, _IONBF, 0);
  printf("fopencookie wrote: %d\n", (int)fwrite("abcd", 1, 4, stream));
  fflush(stdout);
  fclose(stream);
}

/* Leaving: the handlers run last first. */
static int last(int unused) { puts("atexit: one with a parameter and a result"); return 0; }
static int first() { puts("atexit: one that answers"); return 1; }

int main(void) {
  sorted("plain", (compare)number);
  sorted("a third parameter", (compare)three);
  sorted("long long", (compare)wide);
  trees((compare)number);
  trees((compare)three);
  threads();
  files_and_folders();
  others();
  atexit((void (*)(void))first);
  atexit((void (*)(void))last);
  return 0;
}
