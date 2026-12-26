#include <assert.h>
#include <bare.h>
#include <js.h>

extern const char *pack_words(void); // of words/words.c, built by libraries.sh

static js_value_t *
pack_hello(js_env_t *env, js_callback_info_t *info) {
  js_value_t *result;
  int err = js_create_string_utf8(env, (const utf8_t *) pack_words(), -1, &result);
  assert(err == 0);
  return result;
}

static js_value_t *
pack_hello_exports(js_env_t *env, js_value_t *exports) {
  js_value_t *fn;
  int err = js_create_function(env, "hello", -1, pack_hello, NULL, &fn);
  assert(err == 0);
  err = js_set_named_property(env, exports, "hello", fn);
  assert(err == 0);
  return exports;
}

BARE_MODULE(pack_hello, pack_hello_exports)
