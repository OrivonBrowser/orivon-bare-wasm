// flags: -lffi
// build: pic
// A place in the table that a closure of one type had is given one of another: a pointer called both times as the first
// type calls what is there now.
#include <ffi.h>
#include <stdio.h>

static void one(ffi_cif *cif, void *ret, void **args, void *data) { (void)cif, (void)data; *(ffi_sarg *)ret = *(int *)args[0] + 1; }
static void two(ffi_cif *cif, void *ret, void **args, void *data) { (void)cif, (void)data; *(ffi_sarg *)ret = *(int *)args[0] * 2; }

static void make(void (*function)(ffi_cif *, void *, void **, void *), int count) {
  static ffi_type *kinds[] = {&ffi_type_sint, &ffi_type_sint};
  static ffi_cif cif;
  void *code;
  ffi_closure *closure = ffi_closure_alloc(sizeof *closure, &code);
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, count, &ffi_type_sint, kinds);
  ffi_prep_closure_loc(closure, &cif, function, NULL, code);
  int (*volatile call)(int) = (int (*)(int))code;
  for (int i = 0; i < 3; i++) printf("%d\n", call(20));
  ffi_closure_free(closure);
}

int main(void) {
  make(one, 1);
  make(two, 2);
  make(one, 1);
  return 0;
}
