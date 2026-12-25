#include <string.h>
#include <unistd.h>
#include <wasi/api.h>
#include "orivon_any.h"

enum { MOST = 16, KNOWN = 32 };

/* The pairs found to match, so that a callback called over and over costs one host call. A thread keeps its own. */
static _Thread_local struct {
  __orivon_function function;
  const char *type;
} known[KNOWN];

static int kind_of(char letter) {
  switch (letter) {
    case 'l': return __WASI_WASM_VALUE_TYPE_I64;
    case 'f': return __WASI_WASM_VALUE_TYPE_F32;
    case 'd': return __WASI_WASM_VALUE_TYPE_F64;
    default: return __WASI_WASM_VALUE_TYPE_I32;
  }
}

static int integer(int kind) {
  return kind == __WASI_WASM_VALUE_TYPE_I32 || kind == __WASI_WASM_VALUE_TYPE_I64;
}

struct signature {
  __wasi_reflection_result_t info;
  __wasi_wasm_value_type_t parameters[MOST], results[1];
};

static int reflect(__orivon_function function, struct signature *found) {
  return __wasi_reflect_signature((__wasi_function_pointer_t)function, found->parameters, MOST, found->results, 1, &found->info) == 0;
}

int __orivon_is(__orivon_function function, const char *type) {
  unsigned slot = ((uintptr_t)function ^ ((uintptr_t)type >> 2)) % KNOWN;
  if (known[slot].function == function && known[slot].type == type) return 1;
  struct signature found;
  if (!reflect(function, &found)) return 1;
  unsigned parameters = strlen(type + 1), results = type[0] != 'v';
  if (found.info.arguments != parameters || found.info.results != results) return 0;
  if (results && found.results[0] != kind_of(type[0])) return 0;
  for (unsigned i = 0; i < parameters; i++)
    if (found.parameters[i] != kind_of(type[1 + i])) return 0;
  if (found.info.cacheable) {
    known[slot].function = function;
    known[slot].type = type;
  }
  return 1;
}

static _Noreturn void unfit(void) {
  static const char line[] = "libc: a function was called back through a type it cannot take (a float for an integer)\n";
  (void)!write(2, line, sizeof line - 1);
  __builtin_trap();
}

long long __orivon_call_as(__orivon_function function, const char *type, const long long *given) {
  struct signature found;
  unsigned char values[MOST * 8], length = 0;
  unsigned long long result = 0;
  if (!reflect(function, &found)) unfit();
  unsigned parameters = strlen(type + 1);
  for (unsigned i = 0; i < found.info.arguments; i++) {
    int want = found.parameters[i], have = i < parameters ? kind_of(type[1 + i]) : want;
    long long word = i < parameters ? given[i] : 0;
    if (want != have && !(integer(want) && integer(have))) unfit();
    unsigned size = want == __WASI_WASM_VALUE_TYPE_I32 || want == __WASI_WASM_VALUE_TYPE_F32 ? 4 : 8;
    memcpy(values + length, &word, size);
    length += size;
  }
  int gives = found.info.results ? found.results[0] : -1, takes = type[0] == 'v' ? -1 : kind_of(type[0]);
  if (gives >= 0 && takes >= 0 && gives != takes && !(integer(gives) && integer(takes))) unfit();
  if (__wasi_call_dynamic((__wasi_function_pointer_t)function, values, length, (uint8_t *)&result, sizeof result, 0) != 0)
    __builtin_trap();
  return gives == __WASI_WASM_VALUE_TYPE_I32 ? (long long)(int32_t)result : (long long)result;
}
