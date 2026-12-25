// flags: -lffi
// build: pic
// Functions made at run time: what a binding hands to qsort or keeps as a callback.
#include <ffi.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

struct pair { int n; int m; };

static void compare (ffi_cif *cif, void *ret, void **args, void *data)
{
  (void)cif;
  int a = **(int **)args[0], b = **(int **)args[1];
  *(ffi_sarg *)ret = (a > b) - (a < b);
  ++*(int *)data;
}
static void combine (ffi_cif *cif, void *ret, void **args, void *data)
{
  (void)cif; (void)data;
  struct pair p = *(struct pair *)args[0];
  struct pair out = { p.n + (int)*(long long *)args[1], p.m + (int)*(double *)args[2] };
  *(struct pair *)ret = out;
}
static void count (ffi_cif *cif, void *ret, void **args, void *data)
{
  (void)cif; (void)data;
  *(double *)ret = *(int *)args[0] + *(double *)args[1] + *(int *)args[2];
}
static void *thread (void *function) { return (void *)(long)(((int (*)(const void *, const void *))function)((int[]){ 2 }, (int[]){ 1 })); }

int main (void)
{
  void *code;
  ffi_closure *closure = ffi_closure_alloc(sizeof *closure, &code);
  if (closure == NULL) { printf("no closure\n"); return 1; }
  ffi_type *two[] = { &ffi_type_pointer, &ffi_type_pointer };
  ffi_cif cif;
  int calls = 0, values[] = { 3, 1, 2 };
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 2, &ffi_type_sint, two);
  printf("%d\n", ffi_prep_closure_loc(closure, &cif, compare, &calls, code));
  qsort(values, 3, sizeof *values, (int (*)(const void *, const void *))code);
  printf("sorted %d %d %d, called %d\n", values[0], values[1], values[2], calls > 0);
  pthread_t t; void *answer;
  pthread_create(&t, NULL, thread, code); pthread_join(t, &answer);
  printf("thread %ld\n", (long)answer);
  ffi_closure_free(closure);

  ffi_type *members[] = { &ffi_type_sint, &ffi_type_sint, NULL }, pair_type = { 0, 0, FFI_TYPE_STRUCT, members };
  ffi_type *three[] = { &pair_type, &ffi_type_sint64, &ffi_type_double };
  closure = ffi_closure_alloc(sizeof *closure, &code);
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 3, &pair_type, three);
  ffi_prep_closure_loc(closure, &cif, combine, NULL, code);
  struct pair p = ((struct pair (*)(struct pair, long long, double))code)((struct pair){ 1, 2 }, 10, 20.5);
  printf("pair %d %d\n", p.n, p.m);
  ffi_closure_free(closure);

  ffi_type *var[] = { &ffi_type_sint, &ffi_type_double, &ffi_type_sint };
  closure = ffi_closure_alloc(sizeof *closure, &code);
  ffi_prep_cif_var(&cif, FFI_DEFAULT_ABI, 1, 3, &ffi_type_double, var);
  ffi_prep_closure_loc(closure, &cif, count, NULL, code);
  printf("var %g\n", ((double (*)(int, ...))code)(1, 2.5, 4));
  return 0;
}
