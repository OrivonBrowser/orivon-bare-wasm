// scandir with no filter, no comparison and neither: a NULL one leaves every entry, unsorted.
// covers: f:scandir f:scandirat f:alphasort
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int starts_a(const struct dirent *d) { return d->d_name[0] == 'a'; }

static void show(const char *how, int n, struct dirent **list) {
  // Sorted here, since the order without a comparison is the folder's own.
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && strcmp(list[j - 1]->d_name, list[j]->d_name) > 0; j--) {
      struct dirent *t = list[j]; list[j] = list[j - 1]; list[j - 1] = t;
    }
  printf("%s: %d", how, n);
  for (int i = 0; i < n; i++) { printf(" %s", list[i]->d_name); free(list[i]); }
  printf("\n");
  free(list);
}

int main(void) {
  struct dirent **list;
  int n;
  mkdir("d", 0755);
  const char *names[] = { "b", "aa", "c", "a" };
  for (int i = 0; i < 4; i++) {
    char path[16];
    snprintf(path, sizeof path, "d/%s", names[i]);
    close(open(path, O_CREAT | O_WRONLY, 0600));
  }
  n = scandir("d", &list, NULL, NULL); show("neither", n, list);
  n = scandir("d", &list, starts_a, NULL); show("filter alone", n, list);
  n = scandir("d", &list, NULL, alphasort);
  printf("sorted: %d, first %s, last %s\n", n, list[0]->d_name, list[n - 1]->d_name);
  n = scandirat(AT_FDCWD, "d", &list, NULL, NULL); show("scandirat neither", n, list);
  n = scandir("d/a", &list, NULL, NULL); printf("of a file: %d\n", n);
  for (int i = 0; i < 4; i++) { char path[16]; snprintf(path, sizeof path, "d/%s", names[i]); unlink(path); }
  rmdir("d");
  return 0;
}
