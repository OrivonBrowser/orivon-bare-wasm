#ifndef ORIVON_FFI_INTERNAL_H
#define ORIVON_FFI_INTERNAL_H

#include <ffi.h>
#include <wasix/value_type.h>

size_t __ffi_align (size_t at, size_t to);
ffi_status __ffi_layout (ffi_type *type, size_t *offsets);
ffi_type *__ffi_passed (ffi_type *type);
unsigned __ffi_values (ffi_type *type, uint8_t kinds[2]);
uint32_t __ffi_widen (ffi_type *type, const void *from);
int __ffi_returns_through_pointer (ffi_type *rtype);
int __ffi_indirect (ffi_type *type);

#endif
