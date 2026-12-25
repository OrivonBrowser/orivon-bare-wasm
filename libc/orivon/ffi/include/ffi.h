/* The libffi 3.4 interface over the calls the host makes by a type known only when the program runs. */
#ifndef LIBFFI_H
#define LIBFFI_H

#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include <ffitarget.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FFI_VERSION_STRING "3.4.8"
#define FFI_VERSION_NUMBER 30408
#define FFI_64_BIT_MAX 9223372036854775807LL

typedef struct _ffi_type {
  size_t size;
  unsigned short alignment;
  unsigned short type;
  struct _ffi_type **elements;
} ffi_type;

#define FFI_TYPE_VOID       0
#define FFI_TYPE_INT        1
#define FFI_TYPE_FLOAT      2
#define FFI_TYPE_DOUBLE     3
#define FFI_TYPE_LONGDOUBLE 4
#define FFI_TYPE_UINT8      5
#define FFI_TYPE_SINT8      6
#define FFI_TYPE_UINT16     7
#define FFI_TYPE_SINT16     8
#define FFI_TYPE_UINT32     9
#define FFI_TYPE_SINT32     10
#define FFI_TYPE_UINT64     11
#define FFI_TYPE_SINT64     12
#define FFI_TYPE_STRUCT     13
#define FFI_TYPE_POINTER    14
#define FFI_TYPE_COMPLEX    15
#define FFI_TYPE_LAST       FFI_TYPE_COMPLEX

#define FFI_EXTERN extern
#define FFI_API

FFI_EXTERN ffi_type ffi_type_void, ffi_type_uint8, ffi_type_sint8, ffi_type_uint16, ffi_type_sint16,
  ffi_type_uint32, ffi_type_sint32, ffi_type_uint64, ffi_type_sint64, ffi_type_float, ffi_type_double,
  ffi_type_longdouble, ffi_type_pointer, ffi_type_complex_float, ffi_type_complex_double, ffi_type_complex_longdouble;

#define ffi_type_uchar  ffi_type_uint8
#define ffi_type_schar  ffi_type_sint8
#define ffi_type_ushort ffi_type_uint16
#define ffi_type_sshort ffi_type_sint16
#define ffi_type_uint   ffi_type_uint32
#define ffi_type_sint   ffi_type_sint32
#define ffi_type_ulong  ffi_type_uint32
#define ffi_type_slong  ffi_type_sint32

typedef enum { FFI_OK = 0, FFI_BAD_TYPEDEF, FFI_BAD_ABI, FFI_BAD_ARGTYPE } ffi_status;

typedef struct {
  ffi_abi abi;
  unsigned nargs;
  ffi_type **arg_types;
  ffi_type *rtype;
  unsigned bytes;
  unsigned flags;
  FFI_EXTRA_CIF_FIELDS;
} ffi_cif;

#define FFI_FN(f) ((void (*)(void))f)

ffi_status ffi_prep_cif (ffi_cif *cif, ffi_abi abi, unsigned int nargs, ffi_type *rtype, ffi_type **atypes);
ffi_status ffi_prep_cif_var (ffi_cif *cif, ffi_abi abi, unsigned int nfixedargs, unsigned int ntotalargs,
                             ffi_type *rtype, ffi_type **atypes);
void ffi_call (ffi_cif *cif, void (*fn) (void), void *rvalue, void **avalue);
ffi_status ffi_get_struct_offsets (ffi_abi abi, ffi_type *struct_type, size_t *offsets);

/* A closure is a slot of the function table: only a program that was linked for dlopen can make one. */
typedef struct {
  void *ftramp;
  ffi_cif *cif;
  void (*fun) (ffi_cif *, void *, void **, void *);
  void *user_data;
} ffi_closure;

void *ffi_closure_alloc (size_t size, void **code);
void ffi_closure_free (void *);
ffi_status ffi_prep_closure_loc (ffi_closure *, ffi_cif *, void (*fun) (ffi_cif *, void *, void **, void *),
                                 void *user_data, void *codeloc);
ffi_status ffi_prep_closure (ffi_closure *, ffi_cif *, void (*fun) (ffi_cif *, void *, void **, void *), void *user_data)
  __attribute__ ((deprecated ("use ffi_prep_closure_loc instead")));

const char *ffi_get_version (void);
unsigned long ffi_get_version_number (void);
unsigned int ffi_get_default_abi (void);
size_t ffi_get_closure_size (void);

#ifdef __cplusplus
}
#endif

#endif
