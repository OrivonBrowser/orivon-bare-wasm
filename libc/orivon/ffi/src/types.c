// The types libffi names, what a structure of them measures, and how clang's wasm32 ABI passes each.
#include "internal.h"

#define SCALAR(name, c, code) ffi_type name = { sizeof(c), _Alignof(c), code, NULL }
ffi_type ffi_type_void = { 1, 1, FFI_TYPE_VOID, NULL };
SCALAR(ffi_type_uint8, uint8_t, FFI_TYPE_UINT8);
SCALAR(ffi_type_sint8, int8_t, FFI_TYPE_SINT8);
SCALAR(ffi_type_uint16, uint16_t, FFI_TYPE_UINT16);
SCALAR(ffi_type_sint16, int16_t, FFI_TYPE_SINT16);
SCALAR(ffi_type_uint32, uint32_t, FFI_TYPE_UINT32);
SCALAR(ffi_type_sint32, int32_t, FFI_TYPE_SINT32);
SCALAR(ffi_type_uint64, uint64_t, FFI_TYPE_UINT64);
SCALAR(ffi_type_sint64, int64_t, FFI_TYPE_SINT64);
SCALAR(ffi_type_float, float, FFI_TYPE_FLOAT);
SCALAR(ffi_type_double, double, FFI_TYPE_DOUBLE);
SCALAR(ffi_type_longdouble, long double, FFI_TYPE_LONGDOUBLE);
SCALAR(ffi_type_pointer, void *, FFI_TYPE_POINTER);

#define COMPLEX(name, c, part) \
  static ffi_type *name##_elements[] = { &part, NULL }; \
  ffi_type name = { sizeof(c _Complex), _Alignof(c _Complex), FFI_TYPE_COMPLEX, name##_elements }
COMPLEX(ffi_type_complex_float, float, ffi_type_float);
COMPLEX(ffi_type_complex_double, double, ffi_type_double);
COMPLEX(ffi_type_complex_longdouble, long double, ffi_type_longdouble);

size_t __ffi_align (size_t at, size_t to) { return (at + to - 1) / to * to; }

/* A structure without a size yet gets one, and offsets are written when asked for. */
ffi_status __ffi_layout (ffi_type *type, size_t *offsets)
{
  if (type->elements == NULL) return FFI_BAD_TYPEDEF;
  size_t size = 0;
  unsigned short alignment = 1;
  for (ffi_type **element = type->elements; *element != NULL; element++) {
    ffi_type *member = *element;
    if (member->size == 0 && member->type == FFI_TYPE_STRUCT && __ffi_layout(member, NULL) != FFI_OK) return FFI_BAD_TYPEDEF;
    if (member->alignment == 0) return FFI_BAD_TYPEDEF;
    size = __ffi_align(size, member->alignment);
    if (offsets != NULL) *offsets++ = size;
    size += member->size;
    if (member->alignment > alignment) alignment = member->alignment;
  }
  if (size == 0) return FFI_BAD_TYPEDEF;
  if (type->size == 0) {
    type->size = __ffi_align(size, alignment);
    type->alignment = alignment;
  }
  return FFI_OK;
}

/* A structure holding one value, however deeply, is passed as that value; any other, one holding a complex number too, by a
   pointer to a copy. */
ffi_type *__ffi_passed (ffi_type *type)
{
  while (type->type == FFI_TYPE_STRUCT && type->elements[0] != NULL && type->elements[1] == NULL &&
         type->elements[0]->size == type->size && type->elements[0]->type != FFI_TYPE_COMPLEX)
    type = type->elements[0];
  return type;
}

/* The WebAssembly values one argument of the type takes: none, one, or two for a long double. */
unsigned __ffi_values (ffi_type *type, uint8_t kinds[2])
{
  switch (__ffi_passed(type)->type) {
    case FFI_TYPE_VOID: return 0;
    case FFI_TYPE_FLOAT: kinds[0] = WASIX_VALUE_TYPE_F32; return 1;
    case FFI_TYPE_DOUBLE: kinds[0] = WASIX_VALUE_TYPE_F64; return 1;
    case FFI_TYPE_UINT64:
    case FFI_TYPE_SINT64: kinds[0] = WASIX_VALUE_TYPE_I64; return 1;
    case FFI_TYPE_LONGDOUBLE: kinds[0] = kinds[1] = WASIX_VALUE_TYPE_I64; return 2;
    default: kinds[0] = WASIX_VALUE_TYPE_I32; return 1;
  }
}

/* The value widened to the i32 a small integer travels as. */
uint32_t __ffi_widen (ffi_type *type, const void *from)
{
  switch (type->type) {
    case FFI_TYPE_UINT8: return *(const uint8_t *)from;
    case FFI_TYPE_SINT8: return (uint32_t)(int32_t)*(const int8_t *)from;
    case FFI_TYPE_UINT16: return *(const uint16_t *)from;
    case FFI_TYPE_SINT16: return (uint32_t)(int32_t)*(const int16_t *)from;
    default: return *(const uint32_t *)from;
  }
}

/* A result that does not fit one value is written through a pointer the caller passes first. */
int __ffi_returns_through_pointer (ffi_type *rtype)
{
  ffi_type *type = __ffi_passed(rtype);
  return type->type == FFI_TYPE_STRUCT || type->type == FFI_TYPE_COMPLEX || type->type == FFI_TYPE_LONGDOUBLE;
}
