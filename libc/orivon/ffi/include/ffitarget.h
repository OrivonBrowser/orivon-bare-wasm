/* libffi's target header for WebAssembly: one calling convention, that of clang's wasm32 C ABI. */
#ifndef LIBFFI_TARGET_H
#define LIBFFI_TARGET_H

typedef unsigned long ffi_arg;
typedef signed long ffi_sarg;

typedef enum ffi_abi {
  FFI_FIRST_ABI = 0,
  FFI_WASM32,
  FFI_LAST_ABI,
  FFI_DEFAULT_ABI = FFI_WASM32
} ffi_abi;

#define FFI_CLOSURES 1
#define FFI_TRAMPOLINE_SIZE 4
#define FFI_NATIVE_RAW_API 0
// libffi's own word for a build without ffi_raw_call and its kin, which this one does not have.
#define FFI_NO_RAW_API 1
#define FFI_TARGET_HAS_COMPLEX_TYPE
#define FFI_EXTRA_CIF_FIELDS unsigned nfixedargs

#endif
