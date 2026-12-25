// The program's own calls through a pointer of another type.
#include <stdio.h>

static int seen;
static int one(int a) { return a + 1; }
static void quiet(int a) { seen = a; }
static int none(void) { return 9; }
static long long wide(long long a) { return a * 2; }
static int two(int a, int b) { return a * 10 + b; }
static int text(const char *s) { return s[0]; }
static double half(double a) { return a / 2; }
static float third(float a, int b) { return a / 3 + b; }

typedef int (*f0)(void);
typedef int (*f1)(int);
typedef int (*f3)(int, int, int);
typedef long long (*w1)(int);

int main(void) {
  void (*volatile functions[])(void) = {(void (*)(void))one, (void (*)(void))quiet, (void (*)(void))none,
                                        (void (*)(void))wide, (void (*)(void))two, (void (*)(void))text};
  printf("exact %d\n", ((f1)functions[0])(1));
  printf("extra arguments %d\n", ((f3)functions[0])(4, 5, 6));
  ((f1)functions[1])(3);
  printf("no result wanted %d\n", seen);
  printf("no parameter %d\n", ((f1)functions[2])(1));
  printf("int to long long %d\n", ((f1)functions[3])(-21));
  printf("long long result %lld\n", ((w1)functions[4])(2) & 0xfffffffff0LL ? 1LL : 0LL);
  ((void (*)(int, int))functions[4])(1, 2);
  printf("a pointer for an int %d\n", ((int (*)(long))functions[5])((long)"A"));
  // Linux gives each of these whatever another register holds: the program goes on, and only that is said.
  void (*volatile floats[])(void) = {(void (*)(void))half, (void (*)(void))third};
  ((f1)floats[0])(8);
  ((double (*)(int, int))floats[1])(3, 4);
  ((double (*)(double))functions[0])(2.0);
  printf("floats for integers, still running\n");
  // The same places again, of another type and of their own, many times over.
  long sum = 0;
  for (int i = 0; i < 1000; i++) {
    sum += ((f1)functions[i % 2 ? 0 : 2])(i);
    sum += ((int (*)(int, int))functions[4])(i, 1);
  }
  printf("many times %ld\n", sum);
  return 0;
}
