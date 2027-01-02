// Included ahead of an add-on's own sources: the Node-API functions uv/napi.c answers in Node's place, and the add-on's registration, which it calls.
#define napi_make_callback             page_napi_make_callback
#define napi_fatal_exception           page_napi_fatal_exception
#define napi_get_uv_event_loop         page_napi_get_uv_event_loop
#define napi_add_async_cleanup_hook    page_napi_add_async_cleanup_hook
#define napi_remove_async_cleanup_hook page_napi_remove_async_cleanup_hook
#define napi_register_wasm_v1          page_addon_exports
#define napi_escape_handle             page_napi_escape_handle
