// What an add-on that only computes has beside its own exports: `page`, with what addon.h says and written(buffer), which brings an ArrayBuffer the add-on made
// and wrote to since up to date for the page. It asks nothing of the page, so none of uv.c, udp.c and napi.c is in it.

#include "addon.h"

static napi_value
written (napi_env env, napi_callback_info info) {
  napi_value argv[1];
  page_argument(env, info, argv);
  if (emnapi_sync_memory(env, false, &argv[0], 0, NAPI_AUTO_LENGTH) != napi_ok) abort();
  return NULL;
}

// The add-on's own registration, renamed by the build.
napi_value
page_addon_exports (napi_env env, napi_value exports);

NAPI_MODULE_EXPORT napi_value
napi_register_wasm_v1 (napi_env env, napi_value exports) {
  napi_value page;
  napi_property_descriptor members[] = {
    PAGE_MEMORY_MEMBERS,
    {"written", NULL, written, NULL, NULL, NULL, napi_enumerable, NULL},
  };
  exports = page_addon_exports(env, exports);
  napi_create_object(env, &page);
  napi_define_properties(env, page, sizeof(members) / sizeof(members[0]), members);
  napi_set_named_property(env, exports, "page", page);
  return exports;
}
