// Closures: a slot of the function table that the host fills with a function of the asked type, which calls here.
#include <stdlib.h>
#include <string.h>
#include <wasix/closure.h>
#include "internal.h"

/* The arguments arrive packed, one WebAssembly value after another; each is put where the function expects to point. */
static void enter (uint8_t *values, uint8_t *results, void *data)
{
  ffi_closure *closure = data;
  ffi_cif *cif = closure->cif;
  int through = __ffi_returns_through_pointer(cif->rtype);
  void **avalue = __builtin_alloca(cif->nargs * sizeof *avalue);
  unsigned long long *room = __builtin_alloca((cif->nargs + 1) * 16);
  void *rvalue = NULL;
  uint32_t word;
  if (through) {
    memcpy(&word, values, 4);
    rvalue = (void *)(uintptr_t)word;
    values += 4;
  }
  unsigned fixed = cif->flags ? cif->nfixedargs : cif->nargs;
  for (unsigned index = 0; index < fixed; index++) {
    ffi_type *given = cif->arg_types[index], *type = __ffi_passed(given);
    unsigned char *kept = (unsigned char *)(room + index * 2);
    if (__ffi_indirect(given)) {
      memcpy(&word, values, 4);
      avalue[index] = (void *)(uintptr_t)word;
      values += 4;
      continue;
    }
    size_t size = type->type == FFI_TYPE_VOID ? 0 : type->size < 4 ? 4 : type->size;
    memcpy(kept, values, size);
    values += size;
    avalue[index] = kept;
  }
  if (cif->flags) {
    memcpy(&word, values, 4);
    unsigned char *buffer = (unsigned char *)(uintptr_t)word;
    size_t at = 0;
    for (unsigned index = fixed; index < cif->nargs; index++) {
      ffi_type *given = cif->arg_types[index], *type = __ffi_passed(given);
      int indirect = __ffi_indirect(given);
      at = __ffi_align(at, indirect || type->alignment < 4 ? 4 : type->alignment);
      if (indirect) {
        memcpy(&word, buffer + at, 4);
        avalue[index] = (void *)(uintptr_t)word;
      } else
        avalue[index] = buffer + at;
      at += indirect || type->size < 4 ? 4 : type->size;
    }
  }
  _Alignas(16) unsigned char result[16] = { 0 };
  if (!through) rvalue = result;
  closure->fun(cif, rvalue, avalue, closure->user_data);
  if (through) return;
  ffi_type *returned = __ffi_passed(cif->rtype);
  if (returned->type == FFI_TYPE_VOID) return;
  uint8_t kinds[2];
  __ffi_values(returned, kinds);
  memcpy(results, result, kinds[0] == WASIX_VALUE_TYPE_I64 || kinds[0] == WASIX_VALUE_TYPE_F64 ? 8 : 4);
}

void *ffi_closure_alloc (size_t size, void **code)
{
  wasix_function_pointer_t slot;
  if (code == NULL || wasix_closure_allocate(&slot) != 0) return NULL;
  ffi_closure *closure = malloc(size < sizeof *closure ? sizeof *closure : size);
  if (closure == NULL) {
    wasix_closure_free(slot);
    return NULL;
  }
  closure->ftramp = (void *)(uintptr_t)slot;
  *code = closure->ftramp;
  return closure;
}

void ffi_closure_free (void *writable)
{
  ffi_closure *closure = writable;
  if (closure == NULL) return;
  wasix_closure_free((wasix_function_pointer_t)(uintptr_t)closure->ftramp);
  free(closure);
}

ffi_status ffi_prep_closure_loc (ffi_closure *closure, ffi_cif *cif, void (*fun) (ffi_cif *, void *, void **, void *),
                                 void *user_data, void *codeloc)
{
  if (cif->abi != FFI_WASM32) return FFI_BAD_ABI;
  wasix_value_type_t *taken = __builtin_alloca((cif->nargs * 2 + 2) * sizeof *taken), given[2];
  size_t count = 0, results = 0;
  uint8_t kinds[2];
  if (__ffi_returns_through_pointer(cif->rtype))
    taken[count++] = WASIX_VALUE_TYPE_I32;
  else if (__ffi_passed(cif->rtype)->type != FFI_TYPE_VOID) {
    __ffi_values(cif->rtype, kinds);
    given[results++] = kinds[0];
  }
  unsigned fixed = cif->flags ? cif->nfixedargs : cif->nargs;
  for (unsigned index = 0; index < fixed; index++) {
    unsigned n = __ffi_values(cif->arg_types[index], kinds);
    for (unsigned at = 0; at < n; at++) taken[count++] = kinds[at];
  }
  if (cif->flags) taken[count++] = WASIX_VALUE_TYPE_I32;
  *closure = (ffi_closure){ .ftramp = codeloc, .cif = cif, .fun = fun, .user_data = user_data };
  if (wasix_closure_prepare((wasix_function_pointer_t)enter, (wasix_function_pointer_t)(uintptr_t)codeloc,
                            taken, count, given, results, closure) != 0)
    return FFI_BAD_ABI;
  return FFI_OK;
}

ffi_status ffi_prep_closure (ffi_closure *closure, ffi_cif *cif, void (*fun) (ffi_cif *, void *, void **, void *),
                             void *user_data)
{
  return ffi_prep_closure_loc(closure, cif, fun, user_data, closure->ftramp);
}

const char *ffi_get_version (void) { return FFI_VERSION_STRING; }
unsigned long ffi_get_version_number (void) { return FFI_VERSION_NUMBER; }
unsigned int ffi_get_default_abi (void) { return FFI_DEFAULT_ABI; }
size_t ffi_get_closure_size (void) { return sizeof(ffi_closure); }
