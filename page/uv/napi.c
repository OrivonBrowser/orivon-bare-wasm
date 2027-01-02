// page.h over Node-API. The page hands over its functions (PAGE_FUNCTIONS) once, with `page(functions)`, which answers what it calls:
//
//   { turn(after), receive(), resolved(request, error), memory(), allocate(size), release(address), datagram }
//
// `datagram` is where page_datagram is in `memory()`. One add-on has one page. The Node-API functions that need Node itself (a call that drains the microtasks, the loop, an uncaught exception) are here
// too, named by the build in the add-on's own sources: where the browser's event loop is the loop, a call is a call, and microtasks run when it ends.

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include <emnapi.h>
#include <node_api.h>

#include "addon.h"
#include "page.h"

// The page's functions, held once: a datagram asks for one, and looking a name up costs more than the call.
#define PAGE_FUNCTIONS(XX) \
  XX(wake) \
  XX(wakeAfter) \
  XX(bind) \
  XX(send) \
  XX(close) \
  XX(bufferSize) \
  XX(membership) \
  XX(multicastLoop) \
  XX(multicastInterface) \
  XX(interfaces) \
  XX(resolve) \
  XX(uncaught)

enum {
#define XX(name) PAGE_##name,
  PAGE_FUNCTIONS(XX)
#undef XX
    PAGE_FUNCTION_COUNT
};

static const char *const names[] = {
#define XX(name) #name,
  PAGE_FUNCTIONS(XX)
#undef XX
};

static napi_env env;
static napi_ref functions[PAGE_FUNCTION_COUNT];

napi_status
page_napi_fatal_exception (napi_env env, napi_value error);

static napi_status
call (int which, size_t argc, const napi_value *argv, napi_value *answer) {
  napi_value self, function;
  if (functions[which] == NULL || napi_get_reference_value(env, functions[which], &function) != napi_ok || napi_get_undefined(env, &self) != napi_ok) abort();
  return napi_call_function(env, self, function, argc, argv, answer);
}

// What the page answers; NULL when it threw, which is told to it as uncaught.
static napi_value
ask (int which, size_t argc, const napi_value *argv) {
  napi_value answer = NULL;
  if (call(which, argc, argv, &answer) == napi_ok) return answer;
  napi_value error;
  if (napi_get_and_clear_last_exception(env, &error) == napi_ok) page_napi_fatal_exception(env, error);
  return NULL;
}

// A number, or the name of an error.
static int
read_answer (napi_value answer) {
  if (answer == NULL) return UV_UNKNOWN;
  int32_t number = 0;
  if (napi_get_value_int32(env, answer, &number) == napi_ok) return number;
  char name[32];
  size_t length;
  if (napi_get_value_string_utf8(env, answer, name, sizeof(name), &length) == napi_ok) return page_error(name);
  return 0;
}

static napi_value
from_uint32 (uint32_t value) {
  napi_value result;
  napi_create_uint32(env, value, &result);
  return result;
}

static napi_value
from_double (double value) {
  napi_value result;
  napi_create_double(env, value, &result);
  return result;
}

static napi_value
from_bool (bool value) {
  napi_value result;
  napi_get_boolean(env, value, &result);
  return result;
}

static napi_value
from_text (const char *value) {
  napi_value result;
  if (value == NULL) napi_get_undefined(env, &result);
  else napi_create_string_utf8(env, value, NAPI_AUTO_LENGTH, &result);
  return result;
}

static int
ask_number (int which, size_t argc, const napi_value *argv) {
  return read_answer(ask(which, argc, argv));
}

// Values made here would live as long as the call the page made, which may be one for thousands of datagrams.
#define SCOPED(...) \
  napi_handle_scope scope; \
  napi_open_handle_scope(env, &scope); \
  __VA_ARGS__; \
  napi_close_handle_scope(env, scope);

void
page_wake (void) {
  SCOPED(ask(PAGE_wake, 0, NULL))
}

void
page_wake_after (double ms) {
  SCOPED(napi_value argv[] = {from_double(ms)}; ask(PAGE_wakeAfter, 1, argv))
}

int
page_udp_bind (uint32_t socket, unsigned int flags) {
  SCOPED(napi_value argv[] = {from_uint32(socket), from_bool(flags & UV_UDP_IPV6ONLY), from_bool(flags & UV_UDP_REUSEADDR)}; int answer = ask_number(PAGE_bind, 3, argv))
  return answer;
}

void
page_udp_send (void) {
  SCOPED(ask(PAGE_send, 0, NULL))
}

void
page_udp_close (uint32_t socket) {
  SCOPED(napi_value argv[] = {from_uint32(socket)}; ask(PAGE_close, 1, argv))
}

int
page_udp_buffer_size (uint32_t socket, bool receive, int value) {
  SCOPED(napi_value argv[] = {from_uint32(socket), from_bool(receive), from_double(value)}; int answer = ask_number(PAGE_bufferSize, 3, argv))
  return answer;
}

int
page_udp_membership (uint32_t socket, const char *group, const char *interface_addr, const char *source, bool join) {
  SCOPED(napi_value argv[] = {from_uint32(socket), from_text(group), from_text(interface_addr), from_text(source), from_bool(join)}; int answer = ask_number(PAGE_membership, 5, argv))
  return answer;
}

int
page_udp_multicast_loop (uint32_t socket, bool on) {
  SCOPED(napi_value argv[] = {from_uint32(socket), from_bool(on)}; int answer = ask_number(PAGE_multicastLoop, 2, argv))
  return answer;
}

int
page_udp_multicast_interface (uint32_t socket, const char *interface_addr) {
  SCOPED(napi_value argv[] = {from_uint32(socket), from_text(interface_addr)}; int answer = ask_number(PAGE_multicastInterface, 2, argv))
  return answer;
}

int
page_interfaces (void) {
  SCOPED(napi_value argv[] = {from_uint32(PAGE_INTERFACES_MAX), from_uint32(sizeof(page_interface_t))}; int answer = ask_number(PAGE_interfaces, 2, argv))
  return answer;
}

int
page_resolve (void *request, const char *name, int family) {
  SCOPED(napi_value argv[] = {from_uint32((uint32_t) (uintptr_t) request), from_text(name), from_uint32(family)}; int answer = ask_number(PAGE_resolve, 3, argv))
  return answer;
}

napi_status
page_napi_make_callback (napi_env env, napi_async_context context, napi_value receiver, napi_value function, size_t argc, const napi_value *argv, napi_value *result) {
  (void) context;
  return napi_call_function(env, receiver, function, argc, argv, result);
}

// Thrown by the page in a task of its own: an exception may not pass through the add-on's frames, which would be left half done.
napi_status
page_napi_fatal_exception (napi_env env, napi_value error) {
  (void) env;
  return call(PAGE_uncaught, 1, &error, NULL);
}

napi_status
page_napi_get_uv_event_loop (node_api_basic_env env, struct uv_loop_s **loop) {
  (void) env;
  *loop = uv_default_loop();
  return napi_ok;
}

// A page has no teardown that could wait.
napi_status
page_napi_add_async_cleanup_hook (node_api_basic_env env, napi_async_cleanup_hook hook, void *data, napi_async_cleanup_hook_handle *handle) {
  (void) env;
  (void) hook;
  (void) data;
  if (handle != NULL) *handle = (napi_async_cleanup_hook_handle) functions;
  return napi_ok;
}

napi_status
page_napi_remove_async_cleanup_hook (napi_async_cleanup_hook_handle handle) {
  (void) handle;
  return napi_ok;
}

static size_t
arguments (napi_callback_info info, size_t argc, napi_value *argv) {
  if (napi_get_cb_info(env, info, &argc, argv, NULL, NULL) != napi_ok) abort();
  return argc;
}

static napi_value
turn (napi_env env, napi_callback_info info) {
  napi_value argv[1];
  arguments(info, 1, argv);
  bool after = false;
  napi_get_value_bool(env, argv[0], &after);
  page_turn(after);
  return NULL;
}

static napi_value
receive (napi_env env, napi_callback_info info) {
  (void) env;
  (void) info;
  page_receive();
  return NULL;
}

static napi_value
resolved (napi_env env, napi_callback_info info) {
  napi_value argv[2];
  arguments(info, 2, argv);
  uint32_t request = 0;
  napi_get_value_uint32(env, argv[0], &request);
  page_resolved((void *) (uintptr_t) request, read_answer(argv[1]));
  return NULL;
}

static napi_value
connect_page (napi_env env, napi_callback_info info) {
  napi_value argv[1], result;
  arguments(info, 1, argv);
  for (int i = 0; i < PAGE_FUNCTION_COUNT; i++) {
    napi_value function;
    if (napi_get_named_property(env, argv[0], names[i], &function) != napi_ok) abort();
    if (functions[i] != NULL) napi_delete_reference(env, functions[i]);
    if (napi_create_reference(env, function, 1, &functions[i]) != napi_ok) abort();
  }

  napi_property_descriptor members[] = {
    {"turn", NULL, turn, NULL, NULL, NULL, napi_enumerable, NULL},
    {"receive", NULL, receive, NULL, NULL, NULL, napi_enumerable, NULL},
    {"resolved", NULL, resolved, NULL, NULL, NULL, napi_enumerable, NULL},
    PAGE_MEMORY_MEMBERS,
    {"datagram", NULL, NULL, NULL, NULL, from_uint32((uint32_t) (uintptr_t) &page_datagram), napi_enumerable, NULL},
  };
  napi_create_object(env, &result);
  napi_define_properties(env, result, sizeof(members) / sizeof(members[0]), members);
  return result;
}

napi_value
page_exports (napi_env given, napi_value exports) {
  env = given;
  napi_value function;
  napi_create_function(env, "page", NAPI_AUTO_LENGTH, connect_page, NULL, &function);
  napi_set_named_property(env, exports, "page", function);
  return exports;
}

// The add-on's own registration, renamed by the build.
napi_value
page_addon_exports (napi_env env, napi_value exports);

NAPI_MODULE_EXPORT napi_value
napi_register_wasm_v1 (napi_env env, napi_value exports) {
  return page_exports(env, page_addon_exports(env, exports));
}
