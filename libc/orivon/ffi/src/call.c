// ffi_prep_cif and ffi_call: the arguments are packed as the host's call by type takes them.
#include <alloca.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <wasix/call_dynamic.h>
#include "internal.h"

int __ffi_indirect (ffi_type *type)
{
  unsigned short kind = __ffi_passed(type)->type;
  return kind == FFI_TYPE_STRUCT || kind == FFI_TYPE_COMPLEX;
}

static ffi_status prepare (ffi_type *type)
{
  if (type == NULL) return FFI_BAD_TYPEDEF;
  if (type->type > FFI_TYPE_LAST) return FFI_BAD_TYPEDEF;
  if (type->type == FFI_TYPE_STRUCT && type->size == 0) return __ffi_layout(type, NULL);
  return type->size == 0 ? FFI_BAD_TYPEDEF : FFI_OK;
}

static ffi_status prepare_cif (ffi_cif *cif, ffi_abi abi, unsigned fixed, unsigned total, ffi_type *rtype, ffi_type **atypes)
{
  if (abi <= FFI_FIRST_ABI || abi >= FFI_LAST_ABI) return FFI_BAD_ABI;
  ffi_status status = prepare(rtype);
  for (unsigned at = 0; status == FFI_OK && at < total; at++) status = prepare(atypes[at]);
  if (status != FFI_OK) return status;
  *cif = (ffi_cif){ .abi = abi, .nargs = total, .arg_types = atypes, .rtype = rtype, .nfixedargs = fixed };
  return FFI_OK;
}

ffi_status ffi_prep_cif (ffi_cif *cif, ffi_abi abi, unsigned int nargs, ffi_type *rtype, ffi_type **atypes)
{
  ffi_status status = prepare_cif(cif, abi, nargs, nargs, rtype, atypes);
  if (status == FFI_OK) cif->flags = 0;
  return status;
}

ffi_status ffi_prep_cif_var (ffi_cif *cif, ffi_abi abi, unsigned int nfixedargs, unsigned int ntotalargs,
                             ffi_type *rtype, ffi_type **atypes)
{
  if (nfixedargs > ntotalargs) return FFI_BAD_ARGTYPE;
  for (unsigned at = nfixedargs; at < ntotalargs; at++) {
    ffi_type *type = atypes[at];
    /* What C promotes cannot be passed after the fixed arguments. */
    if (type == NULL) return FFI_BAD_TYPEDEF;
    if (type->type == FFI_TYPE_FLOAT || (type->type != FFI_TYPE_STRUCT && type->type != FFI_TYPE_COMPLEX && type->size < 4))
      return FFI_BAD_ARGTYPE;
  }
  ffi_status status = prepare_cif(cif, abi, nfixedargs, ntotalargs, rtype, atypes);
  if (status == FFI_OK) cif->flags = 1;
  return status;
}

ffi_status ffi_get_struct_offsets (ffi_abi abi, ffi_type *type, size_t *offsets)
{
  if (abi <= FFI_FIRST_ABI || abi >= FFI_LAST_ABI) return FFI_BAD_ABI;
  if (type->type != FFI_TYPE_STRUCT) return FFI_BAD_TYPEDEF;
  return __ffi_layout(type, offsets);
}

/* An argument passed by pointer is the callee's to change, so it gets a copy. */
static const void *copy (void *room, const ffi_type *type, const void *from)
{
  return memcpy(room, from, type->size);
}

void ffi_call (ffi_cif *cif, void (*fn) (void), void *rvalue, void **avalue)
{
  int through = __ffi_returns_through_pointer(cif->rtype);
  size_t slots = cif->nargs * 2 + 2;
  unsigned char *values = alloca(slots * 8);
  size_t length = 0;
  uint32_t word;
#define PUT(from, size) (memcpy(values + length, (from), (size)), length += (size))
  if (through) {
    void *into = rvalue != NULL ? rvalue : alloca(cif->rtype->size);
    word = (uint32_t)(uintptr_t)into;
    PUT(&word, 4);
  }
  unsigned fixed = cif->flags ? cif->nfixedargs : cif->nargs;
  for (unsigned index = 0; index < fixed; index++) {
    ffi_type *given = cif->arg_types[index], *type = __ffi_passed(given);
    if (__ffi_indirect(given)) {
      word = (uint32_t)(uintptr_t)copy(__builtin_alloca_with_align(given->size, 128), given, avalue[index]);
      PUT(&word, 4);
    } else if (type->type == FFI_TYPE_VOID) {
      continue;
    } else if (type->size < 4) {
      word = __ffi_widen(type, avalue[index]);
      PUT(&word, 4);
    } else
      PUT(avalue[index], type->size);
  }
  if (cif->flags) {
    size_t room = 16;
    for (unsigned index = fixed; index < cif->nargs; index++) room += __ffi_align(cif->arg_types[index]->size, 16) + 16;
    unsigned char *buffer = __builtin_alloca_with_align(room, 128);
    size_t at = 0;
    for (unsigned index = fixed; index < cif->nargs; index++) {
      ffi_type *given = cif->arg_types[index], *type = __ffi_passed(given);
      if (__ffi_indirect(given)) {
        word = (uint32_t)(uintptr_t)copy(__builtin_alloca_with_align(given->size, 128), given, avalue[index]);
        at = __ffi_align(at, 4);
        memcpy(buffer + at, &word, 4);
        at += 4;
      } else if (type->size < 4) {
        word = __ffi_widen(type, avalue[index]);
        at = __ffi_align(at, 4);
        memcpy(buffer + at, &word, 4);
        at += 4;
      } else {
        at = __ffi_align(at, type->alignment);
        memcpy(buffer + at, avalue[index], type->size);
        at += type->size;
      }
    }
    word = (uint32_t)(uintptr_t)buffer;
    PUT(&word, 4);
  }
  union { uint32_t i32; uint64_t i64; unsigned char bytes[16]; } result = { 0 };
  ffi_type *returned = __ffi_passed(cif->rtype);
  uint8_t kinds[2];
  size_t expected = through || returned->type == FFI_TYPE_VOID ? 0 :
    __ffi_values(returned, kinds) && kinds[0] != WASIX_VALUE_TYPE_I32 && kinds[0] != WASIX_VALUE_TYPE_F32 ? 8 : 4;
  if (wasix_call_dynamic((wasix_function_pointer_t)fn, values, length, &result, expected, 0) != 0) {
    /* To the page's console: the program's stderr is its own. */
    syslog(LOG_ERR, "libffi: the function cannot be called (%s)", strerror(errno));
    abort();
  }
#undef PUT
  if (rvalue == NULL || through || returned->type == FFI_TYPE_VOID) return;
  /* An integer narrower than a register is returned as a whole one; a structure of one only fills itself. */
  if (returned->size < 4 && cif->rtype->type != FFI_TYPE_STRUCT) {
    ffi_arg wide = __ffi_widen(returned, &result);
    memcpy(rvalue, &wide, sizeof wide);
  } else
    memcpy(rvalue, &result, returned->size);
}
