// Runs on the computer that builds. Compiles each script it is told of as the engine's binding does, with the same engine, and writes the bytecode.
//   precompile <out.bin>, and on stdin a line for each: <name>\t<file>\t<argument,argument>
// On stdout a line for each: `made <name>\t<hash>\t<where in out.bin>\t<bytes>`, or `left <name>\t<why>` for what is no script, such as an ES module.
#include <quickjs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "precompiled.h"

int
main (int argc, char **argv) {
  if (argc != 2) return 64;
  FILE *out = fopen(argv[1], "wb");
  if (out == NULL) return perror(argv[1]), 1;

  JSRuntime *runtime = JS_NewRuntime();
  JS_SetMaxStackSize(runtime, 0);
  JSContext *context = JS_NewContext(runtime);

  char line[8192];
  size_t at = 0;
  while (fgets(line, sizeof(line), stdin)) {
    line[strcspn(line, "\n")] = '\0';
    char *name = strtok(line, "\t"), *path = strtok(NULL, "\t"), *list = strtok(NULL, "\t");
    if (list == NULL) return fprintf(stderr, "not a script: %s\n", line), 1;

    const char *args[16];
    size_t arg_lens[16], args_len = 0;
    for (char *arg = strtok(list, ","); arg && args_len < 16; arg = strtok(NULL, ",")) {
      args[args_len] = arg;
      arg_lens[args_len++] = strlen(arg);
    }

    FILE *file = fopen(path, "rb");
    if (file == NULL) return perror(path), 1;
    fseek(file, 0, SEEK_END);
    size_t source_len = ftell(file);
    rewind(file);
    char *source = malloc(source_len + 1);
    if (fread(source, 1, source_len, file) != source_len) return perror(path), 1;
    fclose(file);

    size_t text_len;
    char *text = js_function_text("", 0, args, arg_lens, args_len, source, source_len, &text_len);
    JSValue bytecode = JS_Eval(context, text, text_len, name, JS_EVAL_TYPE_GLOBAL | JS_EVAL_FLAG_COMPILE_ONLY | JS_EVAL_FLAG_EXTRA_FIRST_LINE);

    if (JS_IsException(bytecode)) {
      JSValue error = JS_GetException(context);
      const char *why = JS_ToCString(context, error);
      printf("left %s\t%s\n", name, why);
      JS_FreeCString(context, why);
      JS_FreeValue(context, error);
    } else {
      size_t len;
      uint8_t *data = JS_WriteCompiled(context, &len, bytecode, text, text_len);
      if (data == NULL || fwrite(data, 1, len, out) != len) return fprintf(stderr, "cannot write %s\n", name), 1;
      printf("made %s\t%016llx\t%zu\t%zu\n", name, (unsigned long long) js_precompiled_hash(text, text_len), at, len);
      at += len;
      js_free(context, data);
      JS_FreeValue(context, bytecode);
    }
    free(text);
    free(source);
  }

  JS_FreeContext(context);
  JS_FreeRuntime(runtime);
  return fclose(out) == 0 ? 0 : 1;
}
