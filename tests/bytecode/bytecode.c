// Compiles each file named on stdin as Bare compiles a script, from its source and then from the bytecode of that, and compares the two. A file that sets
// module.exports to a function has it called in both: what it returns has to be the same string.
#include <assert.h>
#include <js.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uv.h>

static js_env_t *env;
static int imported;

static double
ms (uint64_t since) {
  return (uv_hrtime() - since) / 1e6;
}

static js_value_t *
on_import (js_env_t *env, js_value_t *specifier, js_value_t *assertions, js_value_t *referrer, js_value_t *id, void *data) {
  js_value_t *result;
  js_create_object(env, &result);
  imported++;
  return result;
}

// Runs the compiled script and calls what it exports.
static js_value_t *
run (js_value_t *script) {
  js_value_t *undefined, *module, *exports, *result = NULL, *args[5];
  js_get_undefined(env, &undefined);
  js_create_object(env, &module);
  js_create_object(env, &exports);
  js_set_named_property(env, module, "exports", exports);
  for (int i = 0; i < 5; i++) args[i] = undefined;
  args[1] = module;
  args[2] = exports;
  js_on_function_dynamic_import(env, script, on_import, NULL);
  if (js_call_function(env, undefined, script, 5, args, NULL) < 0) return NULL;
  js_get_named_property(env, module, "exports", &exports);
  bool is_function;
  js_is_function(env, exports, &is_function);
  if (is_function) js_call_function(env, undefined, exports, 0, NULL, &result);
  return result;
}

static void
forget_error (void) {
  bool pending;
  js_value_t *error;
  js_is_exception_pending(env, &pending);
  if (pending) js_get_and_clear_last_exception(env, &error);
}

int
main (int argc, char **argv) {
  uv_loop_t *loop = uv_default_loop();
  js_platform_t *platform;
  js_create_platform(loop, NULL, &platform);
  js_create_env(loop, platform, NULL, &env);
  js_handle_scope_t *scope;
  js_open_handle_scope(env, &scope);

  bool call = argc > 1 && strcmp(argv[1], "--call") == 0;
  const char *names[5] = {"require", "module", "exports", "__filename", "__dirname"};
  js_value_t *args[5], *global, *value, *to_string, *empty;
  for (int i = 0; i < 5; i++) js_create_string_utf8(env, (utf8_t *) names[i], -1, &args[i]);
  js_get_global(env, &global);
  js_get_named_property(env, global, "Function", &value);
  js_get_named_property(env, value, "prototype", &value);
  js_get_named_property(env, value, "toString", &to_string);
  js_create_string_utf8(env, (utf8_t *) "", 0, &empty);

  double compile = 0, read = 0;
  size_t source_len = 0, bytecode_len = 0;
  int files = 0, different = 0;
  char name[4096];

  while (fgets(name, sizeof(name), stdin)) {
    name[strcspn(name, "\n")] = '\0';
    FILE *file = fopen(name, "rb");
    if (file == NULL) continue;
    fseek(file, 0, SEEK_END);
    size_t len = ftell(file);
    rewind(file);
    char *text = malloc(len);
    len = fread(text, 1, len, file);
    fclose(file);

    js_handle_scope_t *inner;
    js_open_handle_scope(env, &inner);
    js_value_t *source, *from_source, *from_bytecode;
    js_create_string_utf8(env, (utf8_t *) text, len, &source);
    free(text);

    uint64_t start = uv_hrtime();
    int err = js_compile_function(env, NULL, 0, name, -1, args, 5, 0, source, &from_source);
    double took = ms(start);

    if (err == 0) { // An ES module is none of ours.
      compile += took;
      files++;
      source_len += len;

      const void *data;
      js_code_cache_t *cache;
      js_create_function_code_cache(env, from_source, &data, &len, &cache);
      bytecode_len += len;

      bool rejected = true;
      start = uv_hrtime();
      err = js_compile_function_with_code_cache(env, NULL, 0, name, -1, args, 5, 0, empty, data, len, &rejected, &from_bytecode);
      read += ms(start);

      js_value_t *a, *b;
      bool same = err == 0 && !rejected;
      if (same) {
        js_call_function(env, from_source, to_string, 0, NULL, &a);
        js_call_function(env, from_bytecode, to_string, 0, NULL, &b);
        js_strict_equals(env, a, b, &same);
      }
      if (same && call) {
        a = run(from_source);
        b = run(from_bytecode);
        same = a && b;
        if (same) js_strict_equals(env, a, b, &same);
        if (a) {
          utf8_t said[4096];
          js_get_value_string_utf8(env, a, said, sizeof(said), NULL);
          printf("%s\n", (char *) said);
        }
      }
      if (!same) printf("different: %s\n", name), different++;
      js_release_code_cache(cache);
    }

    forget_error();
    js_close_handle_scope(env, inner);
  }

  printf("%d files, %.2f MB of source compiled in %.0f ms, their %.2f MB of bytecode read in %.0f ms, %d different\n", files, source_len / 1e6, compile, bytecode_len / 1e6, read, different);
  if (call) printf("%d import() answered\n", imported);
  fflush(stdout);
  return files == 0 || different > 0 || (call && imported != 2);
}
