// build: fork
// wasm: -O0
// A program built with fork and linked with no optimisation, as CPython's build links: its functions must not come out with
// thousands of locals each, or the browser's compiler takes gigabytes to compile one and the program never starts.
// covers: f:fread
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int seed = 1;
static int mix (int a, int b) { return (a * 31 + b) ^ (a >> 7); }

#define STEP(n) total = mix(total, values[(n) % 8] + (n)); values[(n) % 8] += total & 255;
#define TEN(n) STEP(n) STEP(n+1) STEP(n+2) STEP(n+3) STEP(n+4) STEP(n+5) STEP(n+6) STEP(n+7) STEP(n+8) STEP(n+9)
#define HUNDRED(n) TEN(n) TEN(n+10) TEN(n+20) TEN(n+30) TEN(n+40) TEN(n+50) TEN(n+60) TEN(n+70) TEN(n+80) TEN(n+90)
static int big (void) {
  int values[8] = { seed, 2, 3, 4, 5, 6, 7, 8 }, total = 0;
  HUNDRED(0) HUNDRED(100) HUNDRED(200) HUNDRED(300) HUNDRED(400)
  return total;
}

// The most locals a function of this program's own file declares; 0 for a file that is not WebAssembly, as on Linux.
static unsigned char *at, *end;
static unsigned long long number (void) {
  unsigned long long value = 0;
  for (int shift = 0; at < end; shift += 7) {
    unsigned char byte = *at++;
    value |= (unsigned long long)(byte & 127) << shift;
    if (byte < 128) break;
  }
  return value;
}
static unsigned long long most_locals (const char *path) {
  FILE *file = fopen(path, "rb");
  if (file == NULL) return ~0ull;
  fseek(file, 0, SEEK_END);
  long size = ftell(file);
  rewind(file);
  unsigned char *bytes = malloc(size);
  if (bytes == NULL || fread(bytes, 1, size, file) != (size_t)size) return ~0ull;
  fclose(file);
  unsigned long long most = 0;
  if (size > 8 && memcmp(bytes, "\0asm", 4) == 0) {
    for (at = bytes + 8, end = bytes + size; at < end;) {
      int section = *at++;
      unsigned long long length = number();
      unsigned char *next = at + length;
      if (section == 10) {
        for (unsigned long long left = number(); left > 0; left--) {
          unsigned long long body = number(), locals = 0;
          unsigned char *after = at + body;
          for (unsigned long long groups = number(); groups > 0; groups--) { locals += number(); at++; }
          if (locals > most) most = locals;
          at = after;
        }
      }
      at = next;
    }
  }
  free(bytes);
  return most;
}

int main (int argc, char **argv) {
  int before = big();
  pid_t child = fork();
  if (child == 0) _exit(big() == before ? 0 : 1);
  int status = 0;
  waitpid(child, &status, 0);
  printf("the child computed the same: %d\n", WIFEXITED(status) && WEXITSTATUS(status) == 0);
  unsigned long long most = most_locals("/proc/self/exe");
  printf("own file read: %d\n", most != ~0ull);
  printf("no function has thousands of locals: %d\n", most < 2000);
  return 0;
}
