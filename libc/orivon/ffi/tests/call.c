// flags: -lffi
// build: eh
// Calls through libffi with the shapes of arguments and results a binding meets.
// covers: f:cimag f:creal
#include <complex.h>
#include <ffi.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

struct one { double d; };
struct pair { char c; int n; long long big; };

static signed char narrow (unsigned char a, short b) { return (signed char)(a + b); }
static long long wide (long long a, int b, float f, double d) { return a * b + (long long)(f + d); }
static struct one wrap (struct one x, double y) { x.d += y; return x; }
static struct pair bump (struct pair p, int by) { p.c++; p.n += by; p.big *= 3; return p; }
static long double twice (long double x) { return x * 2; }
static void nothing (const char *s) { printf("nothing %s\n", s); }
static int sum (const char *form, ...)
{
  va_list list; va_start(list, form); int total = 0;
  for (; *form; form++) {
    if (*form == 'i') total += va_arg(list, int);
    else if (*form == 'd') total += (int)va_arg(list, double);
    else if (*form == 'l') total += (int)va_arg(list, long long);
    else total += va_arg(list, struct pair).n;
  }
  va_end(list); return total;
}

struct byte { unsigned char c; };
struct wrapped { _Complex double z; };
static struct byte one_byte (struct byte b) { b.c++; return b; }
static struct wrapped conjugate (struct wrapped w) { w.z = conj(w.z); return w; }

int main (void)
{
  ffi_cif cif;
  ffi_type *narrows[] = { &ffi_type_uint8, &ffi_type_sint16 };
  unsigned char a = 200; short b = -300; void *v1[] = { &a, &b }; ffi_arg small = 0;
  printf("%d\n", ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 2, &ffi_type_sint8, narrows));
  ffi_call(&cif, FFI_FN(narrow), &small, v1); printf("narrow %d\n", (int)(ffi_sarg)small);

  ffi_type *wides[] = { &ffi_type_sint64, &ffi_type_sint32, &ffi_type_float, &ffi_type_double };
  long long x = 1LL << 40, w = 0; int y = 3; float f = 1.5f; double d = 2.5; void *v2[] = { &x, &y, &f, &d };
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 4, &ffi_type_sint64, wides);
  ffi_call(&cif, FFI_FN(wide), &w, v2); printf("wide %lld\n", w);

  ffi_type *one_members[] = { &ffi_type_double, NULL }, one_type = { 0, 0, FFI_TYPE_STRUCT, one_members };
  ffi_type *ones[] = { &one_type, &ffi_type_double };
  struct one o = { 1.25 }, out; void *v3[] = { &o, &d };
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 2, &one_type, ones);
  ffi_call(&cif, FFI_FN(wrap), &out, v3); printf("one %g %zu\n", out.d, one_type.size);

  ffi_type *pair_members[] = { &ffi_type_schar, &ffi_type_sint, &ffi_type_sint64, NULL }, pair_type = { 0, 0, FFI_TYPE_STRUCT, pair_members };
  ffi_type *pairs[] = { &pair_type, &ffi_type_sint };
  size_t offsets[3];
  ffi_get_struct_offsets(FFI_DEFAULT_ABI, &pair_type, offsets);
  printf("pair %zu %zu %zu size %zu\n", offsets[0], offsets[1], offsets[2], pair_type.size);
  struct pair p = { 'a', 5, 7 }, q; int by = 10; void *v4[] = { &p, &by };
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 2, &pair_type, pairs);
  ffi_call(&cif, FFI_FN(bump), &q, v4); printf("bump %c %d %lld, kept %c %d\n", q.c, q.n, q.big, p.c, p.n);

  ffi_type *longs[] = { &ffi_type_longdouble };
  long double l = 1.5L, r = 0; void *v5[] = { &l };
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 1, &ffi_type_longdouble, longs);
  ffi_call(&cif, FFI_FN(twice), &r, v5); printf("long %Lg\n", r);

  /* A structure of one small value fills itself only; a structure of one complex number is passed as a structure. */
  ffi_type *byte_members[] = { &ffi_type_uchar, NULL }, byte_type = { 0, 0, FFI_TYPE_STRUCT, byte_members };
  ffi_type *bytes[] = { &byte_type };
  struct byte b1 = { 7 }, pairb[2] = { { 0 }, { 99 } }; void *v8[] = { &b1 };
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 1, &byte_type, bytes);
  ffi_call(&cif, FFI_FN(one_byte), pairb, v8); printf("byte %d %d\n", pairb[0].c, pairb[1].c);

  ffi_type *cx_members[] = { &ffi_type_complex_double, NULL }, cx_type = { 0, 0, FFI_TYPE_STRUCT, cx_members };
  ffi_type *cxs[] = { &cx_type };
  struct wrapped c1 = { 1.0 + 2.0 * I }, c2; void *v9[] = { &c1 };
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 1, &cx_type, cxs);
  ffi_call(&cif, FFI_FN(conjugate), &c2, v9); printf("complex %g %g\n", creal(c2.z), cimag(c2.z));

  ffi_type *strings[] = { &ffi_type_pointer };
  const char *s = "here"; void *v6[] = { &s };
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 1, &ffi_type_void, strings);
  ffi_call(&cif, FFI_FN(nothing), NULL, v6);

  ffi_type *many[] = { &ffi_type_pointer, &ffi_type_sint, &ffi_type_double, &ffi_type_sint64, &pair_type };
  const char *form = "idls"; long long z = 100; ffi_arg total; void *v7[] = { &form, &y, &d, &z, &p };
  printf("%d\n", ffi_prep_cif_var(&cif, FFI_DEFAULT_ABI, 1, 5, &ffi_type_sint, many));
  ffi_call(&cif, FFI_FN(sum), &total, v7); printf("sum %d\n", (int)total);
  return 0;
}
