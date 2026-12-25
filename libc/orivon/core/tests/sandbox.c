// The runner's own safety: on Linux a test sees only the few processes of its sandbox, so a signal to every process stays inside.
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
#ifdef __wasm__
  puts("alone: 1");
#else
  DIR *proc = opendir("/proc");
  int count = 0;
  for (struct dirent *entry; (entry = readdir(proc));) count += atoi(entry->d_name) > 0;
  printf("alone: %d\n", count < 8);
#endif
  return 0;
}
