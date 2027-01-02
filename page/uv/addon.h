#ifndef PAGE_ADDON_H
#define PAGE_ADDON_H

// What the one C file of each add-on that speaks Node-API (napi.c, or plain.c where nothing is asked of the page) has in common: its own memory as the page sees
// it, memory(), allocate(size) and release(address) (../../plugin/runtime/page/memory.cjs), and the function of Node-API that every add-on's C++ asks for.

#include <stdint.h>
#include <stdlib.h>

#include <emnapi.h>
#include <node_api.h>

// emnapi answers nothing for a value the scope did not make (true, false, one of an outer scope), which outlives the scope as it is.
napi_status
page_napi_escape_handle (napi_env env, napi_escapable_handle_scope scope, napi_value value, napi_value *result) {
  napi_status status = napi_escape_handle(env, scope, value, result);
  if (status == napi_ok && *result == NULL) *result = value;
  return status;
}

static void
page_argument (napi_env env, napi_callback_info info, napi_value *argv) {
  size_t argc = 1;
  if (napi_get_cb_info(env, info, &argc, argv, NULL, NULL) != napi_ok) abort();
}

// The whole memory as it is now: a view of it ends when the memory grows, and the page asks again.
static napi_value
memory (napi_env env, napi_callback_info info) {
  (void) info;
  napi_value result = NULL;
  // From 8 on: a view at address 0 is taken for none.
  emnapi_create_memory_view(env, emnapi_uint8_array, (void *) 8, __builtin_wasm_memory_size(0) * 65536 - 8, NULL, NULL, &result);
  return result;
}

static napi_value
allocate (napi_env env, napi_callback_info info) {
  napi_value argv[1];
  page_argument(env, info, argv);
  uint32_t size = 0;
  napi_get_value_uint32(env, argv[0], &size);
  // libsodium's states ask for 64.
  napi_value result = NULL;
  napi_create_uint32(env, (uint32_t) (uintptr_t) aligned_alloc(64, (size + 63) & ~63u), &result);
  return result;
}

static napi_value
release (napi_env env, napi_callback_info info) {
  napi_value argv[1];
  page_argument(env, info, argv);
  uint32_t address = 0;
  napi_get_value_uint32(env, argv[0], &address);
  free((void *) (uintptr_t) address);
  return NULL;
}

#define PAGE_MEMORY_MEMBERS \
  {"memory", NULL, memory, NULL, NULL, NULL, napi_enumerable, NULL}, \
  {"allocate", NULL, allocate, NULL, NULL, NULL, napi_enumerable, NULL}, \
  {"release", NULL, release, NULL, NULL, NULL, napi_enumerable, NULL}

#endif // PAGE_ADDON_H
