// The Intl of a script, from the engine of the host. QuickJS has none, and the thread of this program runs in a Worker whose own JavaScript has a
// full one. intl.js makes the objects a script sees; this file asks the host, in the thread that asks, and holds what the host opened.
//
// Nothing is made before a script uses it: Intl is a property that comes to be at its first use, and the locale methods of String.prototype reach
// intl.js through the callbacks QuickJS has for them. The local time of Date comes the same way. On a host without orivon_intl(), there is no Intl and
// QuickJS's own methods stay.

#include <errno.h>
#include <quickjs.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// INTERFACES.md, C8.
__attribute__((import_module("orivon_32v1"), import_name("intl"))) int
orivon_intl(int op, int handle, const void *in, uint32_t in_len, void *out, uint32_t out_len);

__attribute__((import_module("orivon_32v1"), import_name("syscall"))) long long
orivon_syscall(int number, long long a, long long b, long long c, long long d, long long e, long long f);

enum {
  host_functions = 1000000, // orivon_syscall(): a bit for each function of the module
  host_has_intl = 1,
  op_answer = 0,
  op_close = 1,
  op_compare = 2,
  op_offset = 6,
  op_local_offset = 7,
  op_upper = 39,
  op_lower = 40,
  op_zone_name = 41,

  offset_base = 100000, // An offset in seconds comes with this added, so that it is never below 0
};

static const char intl_js[] = {
#embed "intl.js"
  , 0
};

// What intl.js gave, by context. A place is null until it is filled.
enum {
  slot_intl,        // Intl
  slot_collator_of, // (locales, options) => handle
  slot_number_text, // (value, locales, options) => text
  slot_date_text,   // (time, part, locales, options) => text
  slot_language_of, // (locales) => the number of a language with rules of its own for capitals, or -1
  slot_collator,    // the handle of (undefined, undefined), once asked for
  slot_language,    // the number for undefined, once asked for
};

_Static_assert(slot_language < JS_CONTEXT_VALUE_COUNT, "a context has too few places");

static JSClassID handle_class_id; // What the host opened: closed with the last object that uses it
static JSClassID object_class_id; // An object of one of Intl's classes

typedef struct {
  int kind;
  JSValue state;
} intl_object_t;

static void
on_handle_finalize(JSRuntime *rt, JSValue value) {
  orivon_intl(op_close, (int) (intptr_t) JS_GetOpaque(value, handle_class_id), NULL, 0, NULL, 0);
}

static void
on_object_finalize(JSRuntime *rt, JSValue value) {
  intl_object_t *object = JS_GetOpaque(value, object_class_id);
  if (object == NULL) return;
  JS_FreeValueRT(rt, object->state);
  js_free_rt(rt, object);
}

static void
on_object_mark(JSRuntime *rt, JSValueConst value, JS_MarkFunc *mark) {
  intl_object_t *object = JS_GetOpaque(value, object_class_id);
  if (object != NULL) JS_MarkValue(rt, object->state, mark);
}

static const JSClassDef handle_class = {"IntlHandle", .finalizer = on_handle_finalize};
static const JSClassDef object_class = {"Object", .finalizer = on_object_finalize, .gc_mark = on_object_mark};

// The characters of a string, 16 bits each.
typedef struct {
  const uint16_t *data;
  uint32_t len;
  uint16_t *made;
  uint16_t few[96];
} units_t;

static bool
units_of(JSContext *ctx, JSValueConst string, units_t *units) {
  const uint8_t *narrow;
  units->len = JS_GetStringUnits(string, &narrow, &units->data);
  units->made = NULL;
  if (units->data != NULL) return true;

  uint16_t *data = units->few;
  if (units->len > sizeof(units->few) / sizeof(units->few[0])) {
    data = units->made = js_malloc(ctx, units->len * sizeof(uint16_t));
    if (data == NULL) return false;
  }
  for (uint32_t i = 0; i < units->len; i++) data[i] = narrow[i];
  units->data = data;
  return true;
}

static JSValue
throw_error(JSContext *ctx, JSValueConst class, JSValueConst message) {
  JSValue error = JS_EXCEPTION;
  const char *name = JS_ToCString(ctx, class), *words = JS_ToCString(ctx, message);
  if (name != NULL && words != NULL) {
    if (strcmp(name, "RangeError") == 0) error = JS_NewRangeError(ctx, words);
    else if (strcmp(name, "TypeError") == 0) error = JS_NewTypeError(ctx, words);
    else error = JS_NewError(ctx, words);
  }
  JS_FreeCString(ctx, name);
  JS_FreeCString(ctx, words);
  return JS_IsException(error) ? error : JS_Throw(ctx, error);
}

// The host's errors are the engine's own: a list of a class and its words.
static JSValue
throw_answer(JSContext *ctx, JSValue answer) {
  if (JS_IsException(answer)) return answer;
  JSValue name = JS_GetPropertyUint32(ctx, answer, 0), message = JS_GetPropertyUint32(ctx, answer, 1);
  JSValue thrown = throw_error(ctx, name, message);
  JS_FreeValue(ctx, name);
  JS_FreeValue(ctx, message);
  JS_FreeValue(ctx, answer);
  return thrown;
}

static JSValue
parse(JSContext *ctx, JSValueConst text) {
  size_t len;
  const char *json = JS_ToCStringLen(ctx, &len, text);
  if (json == NULL) return JS_EXCEPTION;
  JSValue value = JS_ParseJSON(ctx, json, len, "<intl>");
  JS_FreeCString(ctx, json);
  return value;
}

// An operation that answers a text.
static JSValue
ask(JSContext *ctx, int op, int handle, JSValueConst given) {
  units_t in;
  if (!units_of(ctx, given, &in)) return JS_EXCEPTION;

  uint16_t few[256], *out = few;
  int len = orivon_intl(op, handle, in.data, in.len, few, sizeof(few) / sizeof(few[0]));
  js_free(ctx, in.made);

  bool failed = len == -EINVAL;
  if (failed) len = orivon_intl(op_answer, 0, NULL, 0, few, sizeof(few) / sizeof(few[0]));
  if (len < 0) return JS_ThrowInternalError(ctx, "the host's Intl refused operation %d with %d", op, -len);

  if ((size_t) len > sizeof(few) / sizeof(few[0])) {
    out = js_malloc(ctx, len * sizeof(uint16_t));
    if (out == NULL) return JS_EXCEPTION;
    orivon_intl(op_answer, 0, NULL, 0, out, len);
  }

  JSValue text = JS_NewStringUTF16(ctx, out, len);
  if (out != few) js_free(ctx, out);
  if (!failed || JS_IsException(text)) return text;

  JSValue answer = parse(ctx, text);
  JS_FreeValue(ctx, text);
  return throw_answer(ctx, answer);
}

static int
compare(JSContext *ctx, int handle, JSValueConst a, JSValueConst b) {
  units_t left, right;
  if (!units_of(ctx, a, &left)) return -1;
  if (!units_of(ctx, b, &right)) {
    js_free(ctx, left.made);
    return -1;
  }
  int order = orivon_intl(op_compare, handle, left.data, left.len, (void *) right.data, right.len);
  js_free(ctx, left.made);
  js_free(ctx, right.made);
  if (order < 0) JS_ThrowInternalError(ctx, "the host's Intl refused a comparison with %d", -order);
  return order;
}

// With V8's words for the one value that has no text.
static JSValue
to_string(JSContext *ctx, JSValueConst value) {
  if (JS_IsSymbol(value)) return JS_ThrowTypeError(ctx, "Cannot convert a Symbol value to a string");
  return JS_ToString(ctx, value);
}

static int
handle_of(JSValueConst value) {
  return (int) (intptr_t) JS_GetOpaque(value, handle_class_id);
}

// What intl.js is given. Each has its arguments as intl.js passes them: none comes from a script unchecked.

static int
number_or_handle(JSContext *ctx, JSValueConst value, int *result) {
  if (!JS_IsObject(value)) return JS_ToInt32(ctx, result, value);
  *result = handle_of(value);
  return 0;
}

// open(op, handle, text): what an operation opens. `handle` is what another one opened, or a number
static JSValue
host_open(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  int op, of;
  units_t in;
  if (JS_ToInt32(ctx, &op, argv[0]) < 0 || number_or_handle(ctx, argv[1], &of) < 0 || !units_of(ctx, argv[2], &in)) return JS_EXCEPTION;
  int handle = orivon_intl(op, of, in.data, in.len, NULL, 0);
  js_free(ctx, in.made);
  // The words of the error are the answer that waits.
  if (handle == -EINVAL) {
    JSValue text = ask(ctx, op_answer, 0, argv[2]);
    if (JS_IsException(text)) return text;
    JSValue answer = parse(ctx, text);
    JS_FreeValue(ctx, text);
    return throw_answer(ctx, answer);
  }
  if (handle < 0) return JS_ThrowInternalError(ctx, "the host's Intl opened nothing with operation %d: %d", op, -handle);

  JSValue value = JS_NewObjectClass(ctx, handle_class_id);
  if (JS_IsException(value)) orivon_intl(op_close, handle, NULL, 0, NULL, 0);
  else JS_SetOpaque(value, (void *) (intptr_t) handle);
  return value;
}

// ask(op, handle, text): `handle` is what open() gave, or a number
static JSValue
host_ask(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  int op, handle;
  if (JS_ToInt32(ctx, &op, argv[0]) < 0 || number_or_handle(ctx, argv[1], &handle) < 0) return JS_EXCEPTION;
  return ask(ctx, op, handle, argv[2]);
}

static JSValue
on_compare(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv, int magic, JSValue *data) {
  JSValue a = to_string(ctx, argv[0]);
  if (JS_IsException(a)) return a;
  JSValue b = to_string(ctx, argv[1]);
  if (JS_IsException(b)) {
    JS_FreeValue(ctx, a);
    return b;
  }
  int order = compare(ctx, handle_of(data[0]), a, b);
  JS_FreeValue(ctx, a);
  JS_FreeValue(ctx, b);
  return order < 0 ? JS_EXCEPTION : JS_NewInt32(ctx, order - 1);
}

// comparer(handle): the function that a Collator's `compare` is
static JSValue
host_comparer(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  return JS_NewCFunctionData(ctx, on_compare, 2, 0, 1, argv);
}

static JSValue
host_parse(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  return parse(ctx, argv[0]);
}

// record(text): the same without a prototype, so that what the host left out is undefined whatever a script did to Object.prototype
static JSValue
host_record(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  JSValue value = parse(ctx, argv[0]);
  if (JS_IsException(value) || JS_SetPrototype(ctx, value, JS_NULL) >= 0) return value;
  JS_FreeValue(ctx, value);
  return JS_EXCEPTION;
}

// The JSON of what intl.js makes: texts, finite numbers, yes and no, null, and objects without a prototype. JS_JSONStringify() keeps its place in arrays
// that a script can reach through Object.prototype.
typedef struct {
  uint16_t *data;
  size_t len, room;
} json_t;

static bool
json_units(JSContext *ctx, json_t *json, const uint16_t *units, size_t len) {
  if (json->len + len > json->room) {
    size_t room = (json->len + len) * 2;
    uint16_t *data = js_realloc(ctx, json->data, room * sizeof(uint16_t));
    if (data == NULL) return false;
    json->data = data;
    json->room = room;
  }
  memcpy(json->data + json->len, units, len * sizeof(uint16_t));
  json->len += len;
  return true;
}

static bool
json_unit(JSContext *ctx, json_t *json, uint16_t unit) {
  return json_units(ctx, json, &unit, 1);
}

static bool
json_text(JSContext *ctx, json_t *json, JSValueConst string, bool quoted) {
  units_t text;
  if (!units_of(ctx, string, &text)) return false;
  bool ok = !quoted || json_unit(ctx, json, '"');
  if (!quoted) ok = json_units(ctx, json, text.data, text.len);
  for (uint32_t i = 0; quoted && ok && i < text.len; i++) {
    uint16_t unit = text.data[i];
    if (unit == '"' || unit == '\\') {
      ok = json_unit(ctx, json, '\\') && json_unit(ctx, json, unit);
    } else if (unit < 0x20) {
      static const char hex[] = "0123456789abcdef";
      uint16_t escape[] = {'\\', 'u', '0', '0', hex[unit >> 4], hex[unit & 15]};
      ok = json_units(ctx, json, escape, 6);
    } else {
      ok = json_unit(ctx, json, unit);
    }
  }
  js_free(ctx, text.made);
  return ok && (!quoted || json_unit(ctx, json, '"'));
}

static bool
json_value(JSContext *ctx, json_t *json, JSValueConst value) {
  if (!JS_IsObject(value)) {
    JSValue text = JS_ToString(ctx, value);
    bool ok = !JS_IsException(text) && json_text(ctx, json, text, JS_IsString(value));
    JS_FreeValue(ctx, text);
    return ok;
  }
  JSPropertyEnum *keys;
  uint32_t len;
  if (JS_GetOwnPropertyNames(ctx, &keys, &len, value, JS_GPN_STRING_MASK) < 0) return false;
  bool ok = json_unit(ctx, json, '{'), first = true;
  for (uint32_t i = 0; ok && i < len; i++) {
    JSValue item = JS_GetProperty(ctx, value, keys[i].atom);
    if (JS_IsUndefined(item)) continue;
    JSValue key = JS_AtomToString(ctx, keys[i].atom);
    ok = !JS_IsException(item) && !JS_IsException(key) && (first || json_unit(ctx, json, ',')) && json_text(ctx, json, key, true) &&
         json_unit(ctx, json, ':') && json_value(ctx, json, item);
    first = false;
    JS_FreeValue(ctx, key);
    JS_FreeValue(ctx, item);
  }
  JS_FreePropertyEnum(ctx, keys, len);
  return ok && json_unit(ctx, json, '}');
}

static JSValue
host_json(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  json_t json = {0};
  JSValue text = json_value(ctx, &json, argv[0]) ? JS_NewStringUTF16(ctx, json.data, json.len) : JS_EXCEPTION;
  js_free(ctx, json.data);
  return text;
}

static JSValue
host_string(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  return to_string(ctx, argv[0]);
}

static JSValue
host_number(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  double number;
  if (JS_IsSymbol(argv[0])) return JS_ThrowTypeError(ctx, "Cannot convert a Symbol value to a number");
  if (JS_IsBigInt(ctx, argv[0])) return JS_ThrowTypeError(ctx, "Cannot convert a BigInt value to a number");
  return JS_ToFloat64(ctx, &number, argv[0]) < 0 ? JS_EXCEPTION : JS_NewFloat64(ctx, number);
}

static JSValue
host_primitive(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  return JS_ToPrimitive(ctx, argv[0], JS_HINT_NUMBER);
}

// slice(text, start, end)
static JSValue
host_slice(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  int start, end;
  units_t units;
  if (JS_ToInt32(ctx, &start, argv[1]) < 0 || JS_ToInt32(ctx, &end, argv[2]) < 0 || !units_of(ctx, argv[0], &units)) return JS_EXCEPTION;
  if ((uint32_t) end > units.len) end = units.len;
  JSValue piece = JS_NewStringUTF16(ctx, units.data + start, end - start);
  js_free(ctx, units.made);
  return piece;
}

static JSValue
host_prototype_of(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  return JS_GetPrototype(ctx, argv[0]);
}

static JSValue
host_object(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  if (JS_IsUndefined(argv[0]) || JS_IsNull(argv[0])) return JS_ThrowTypeError(ctx, "Cannot convert undefined or null to object");
  return JS_ToObject(ctx, argv[0]);
}

static JSValue
host_is_array(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  int is = JS_IsArray(ctx, argv[0]);
  return is < 0 ? JS_EXCEPTION : JS_NewBool(ctx, is);
}

// fail(class, words)
static JSValue
host_fail(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  return throw_error(ctx, argv[0], argv[1]);
}

// create(newTarget, prototype, kind): an object with the prototype of `newTarget`, if that is given and has one, else `prototype`. state() does not know
// it before fill()
static JSValue
host_create(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  intl_object_t *object;
  JSValue prototype = JS_IsUndefined(argv[0]) ? JS_UNDEFINED : JS_GetPropertyStr(ctx, argv[0], "prototype");
  if (JS_IsException(prototype)) return prototype;
  JSValue value = JS_NewObjectProtoClass(ctx, JS_IsObject(prototype) ? prototype : argv[1], object_class_id);
  JS_FreeValue(ctx, prototype);
  if (JS_IsException(value)) return value;
  object = js_malloc(ctx, sizeof(intl_object_t));
  if (object == NULL || JS_ToInt32(ctx, &object->kind, argv[2]) < 0) {
    js_free(ctx, object);
    JS_FreeValue(ctx, value);
    return JS_EXCEPTION;
  }
  object->state = JS_UNDEFINED;
  JS_SetOpaque(value, object);
  return value;
}

// fill(object, state)
static JSValue
host_fill(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  intl_object_t *object = JS_GetOpaque(argv[0], object_class_id);
  JSValue before = object->state;
  object->state = JS_DupValue(ctx, argv[1]);
  JS_FreeValue(ctx, before);
  return JS_DupValue(ctx, argv[0]);
}

// state(value, kind): what fill() gave an object of that kind, else undefined
static JSValue
host_state(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  intl_object_t *object = JS_GetOpaque(argv[0], object_class_id);
  int kind;
  if (object == NULL) return JS_UNDEFINED;
  if (JS_ToInt32(ctx, &kind, argv[1]) < 0) return JS_EXCEPTION;
  return object->kind == kind ? JS_DupValue(ctx, object->state) : JS_UNDEFINED;
}

// define(target, key, value, flags): JS_PROP_CONFIGURABLE 1, JS_PROP_WRITABLE 2, JS_PROP_ENUMERABLE 4
static JSValue
host_define(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  int flags;
  if (JS_ToInt32(ctx, &flags, argv[3]) < 0) return JS_EXCEPTION;
  JSAtom key = JS_ValueToAtom(ctx, argv[1]);
  if (key == JS_ATOM_NULL) return JS_EXCEPTION;
  int err = JS_DefinePropertyValue(ctx, argv[0], key, JS_DupValue(ctx, argv[2]), flags | JS_PROP_THROW);
  JS_FreeAtom(ctx, key);
  return err < 0 ? JS_EXCEPTION : JS_UNDEFINED;
}

// methods(target, source): gives `target` the functions and accessors written in `source`, as the ones of a class are
static JSValue
host_methods(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  JSPropertyEnum *keys;
  uint32_t len;
  if (JS_GetOwnPropertyNames(ctx, &keys, &len, argv[1], JS_GPN_STRING_MASK | JS_GPN_SYMBOL_MASK) < 0) return JS_EXCEPTION;
  int err = 0;
  for (uint32_t i = 0; i < len && err >= 0; i++) {
    JSPropertyDescriptor found;
    err = JS_GetOwnProperty(ctx, &found, argv[1], keys[i].atom);
    if (err <= 0) continue;
    if (found.flags & JS_PROP_GETSET) {
      JS_FreeValue(ctx, found.value);
      err = JS_DefinePropertyGetSet(ctx, argv[0], keys[i].atom, found.getter, found.setter, JS_PROP_CONFIGURABLE);
    } else {
      JS_FreeValue(ctx, found.getter);
      JS_FreeValue(ctx, found.setter);
      err = JS_DefinePropertyValue(ctx, argv[0], keys[i].atom, found.value, JS_PROP_CONFIGURABLE | JS_PROP_WRITABLE);
    }
  }
  JS_FreePropertyEnum(ctx, keys, len);
  return err < 0 ? JS_EXCEPTION : JS_UNDEFINED;
}

static const JSCFunctionListEntry host[] = {
  JS_CFUNC_DEF("open", 3, host_open),
  JS_CFUNC_DEF("ask", 3, host_ask),
  JS_CFUNC_DEF("comparer", 1, host_comparer),
  JS_CFUNC_DEF("parse", 1, host_parse),
  JS_CFUNC_DEF("record", 1, host_record),
  JS_CFUNC_DEF("json", 1, host_json),
  JS_CFUNC_DEF("string", 1, host_string),
  JS_CFUNC_DEF("number", 1, host_number),
  JS_CFUNC_DEF("primitive", 1, host_primitive),
  JS_CFUNC_DEF("slice", 3, host_slice),
  JS_CFUNC_DEF("prototypeOf", 1, host_prototype_of),
  JS_CFUNC_DEF("object", 1, host_object),
  JS_CFUNC_DEF("isArray", 1, host_is_array),
  JS_CFUNC_DEF("fail", 2, host_fail),
  JS_CFUNC_DEF("create", 3, host_create),
  JS_CFUNC_DEF("fill", 2, host_fill),
  JS_CFUNC_DEF("state", 2, host_state),
  JS_CFUNC_DEF("define", 4, host_define),
  JS_CFUNC_DEF("methods", 2, host_methods),
};

// Runs intl.js in a context, once.
static int
prepare(JSContext *ctx) {
  JSValue made = JS_GetContextValue(ctx, slot_intl);
  JS_FreeValue(ctx, made);
  if (!JS_IsNull(made)) return 0;

  // Without its source and lines, a function reads as one of the engine's own: `function Collator() { [native code] }`.
  JSRuntime *rt = JS_GetRuntime(ctx);
  int strip = JS_GetStripInfo(rt);
  JS_SetStripInfo(rt, JS_STRIP_DEBUG);
  JSValue make = JS_Eval(ctx, intl_js, sizeof(intl_js) - 1, "<intl>", JS_EVAL_TYPE_GLOBAL);
  JS_SetStripInfo(rt, strip);
  if (JS_IsException(make)) return -1;

  JSValue functions = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, functions, host, sizeof(host) / sizeof(host[0]));
  JSValue parts = JS_Call(ctx, make, JS_UNDEFINED, 1, &functions);
  JS_FreeValue(ctx, functions);
  JS_FreeValue(ctx, make);
  if (JS_IsException(parts)) return -1;
  JS_SetContextValue(ctx, slot_collator_of, JS_GetPropertyStr(ctx, parts, "collatorOf"));
  JS_SetContextValue(ctx, slot_number_text, JS_GetPropertyStr(ctx, parts, "numberText"));
  JS_SetContextValue(ctx, slot_date_text, JS_GetPropertyStr(ctx, parts, "dateText"));
  JS_SetContextValue(ctx, slot_language_of, JS_GetPropertyStr(ctx, parts, "languageOf"));
  JS_SetContextValue(ctx, slot_intl, JS_GetPropertyStr(ctx, parts, "Intl"));
  JS_FreeValue(ctx, parts);
  return 0;
}

static JSValue
make_intl(JSContext *ctx) {
  return prepare(ctx) < 0 ? JS_EXCEPTION : JS_GetContextValue(ctx, slot_intl);
}

// Calls one of the functions intl.js gave.
static JSValue
call(JSContext *ctx, int slot, int argc, JSValueConst *argv) {
  if (prepare(ctx) < 0) return JS_EXCEPTION;
  JSValue function = JS_GetContextValue(ctx, slot);
  JSValue result = JS_Call(ctx, function, JS_UNDEFINED, argc, argv);
  JS_FreeValue(ctx, function);
  return result;
}

// The locale methods of the built-in objects, called by QuickJS's own functions.

static JSValueConst
argument(int argc, JSValueConst *argv, int i) {
  return argc > i ? argv[i] : JS_UNDEFINED;
}

// The handle of the Collator for a localeCompare().
static JSValue
collator_of(JSContext *ctx, JSValueConst locales, JSValueConst options) {
  bool plain = JS_IsUndefined(locales) && JS_IsUndefined(options);
  if (plain) {
    JSValue handle = JS_GetContextValue(ctx, slot_collator);
    if (!JS_IsNull(handle)) return handle;
  }
  JSValue handle = call(ctx, slot_collator_of, 2, (JSValueConst[]) {locales, options});
  if (plain && !JS_IsException(handle)) JS_SetContextValue(ctx, slot_collator, JS_DupValue(ctx, handle));
  return handle;
}

static JSValue
string_locale_compare(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv) {
  if (JS_IsUndefined(self) || JS_IsNull(self)) return JS_ThrowTypeError(ctx, "String.prototype.localeCompare called on null or undefined");
  JSValue result = JS_EXCEPTION, that = JS_UNDEFINED, handle = JS_UNDEFINED, string = to_string(ctx, self);
  if (!JS_IsException(string)) that = to_string(ctx, argv[0]);
  if (!JS_IsException(string) && !JS_IsException(that)) handle = collator_of(ctx, argument(argc, argv, 1), argument(argc, argv, 2));
  if (JS_IsObject(handle)) {
    int order = compare(ctx, handle_of(handle), string, that);
    if (order >= 0) result = JS_NewInt32(ctx, order - 1);
  }
  JS_FreeValue(ctx, string);
  JS_FreeValue(ctx, that);
  JS_FreeValue(ctx, handle);
  return result;
}

static JSValue
number_to_locale_string(JSContext *ctx, JSValueConst number, int argc, JSValueConst *argv) {
  return call(ctx, slot_number_text, 3, (JSValueConst[]) {number, argument(argc, argv, 0), argument(argc, argv, 1)});
}

// `part` is 1 for the date, 2 for the time and 3 for both
static JSValue
date_to_locale_string(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv, int part) {
  double time;
  if (JS_ThisDateValue(ctx, &time, self) < 0) return JS_EXCEPTION;
  if (time != time) return JS_NewString(ctx, "Invalid Date");
  return call(ctx, slot_date_text, 4, (JSValueConst[]) {JS_NewFloat64(ctx, time), JS_NewInt32(ctx, part), argument(argc, argv, 0), argument(argc, argv, 1)});
}

// 0 where QuickJS changes case itself. From 3 up it is the host, for the languages that have rules of their own.
static int
language_of(JSContext *ctx, int argc, JSValueConst *argv) {
  bool plain = JS_IsUndefined(argument(argc, argv, 0));
  JSValue number = plain ? JS_GetContextValue(ctx, slot_language) : JS_NULL;
  if (JS_IsNull(number)) {
    number = call(ctx, slot_language_of, 1, (JSValueConst[]) {argument(argc, argv, 0)});
    if (JS_IsException(number)) return -1;
    if (plain) JS_SetContextValue(ctx, slot_language, number);
  }
  int language = JS_VALUE_GET_INT(number);
  return language < 0 ? 0 : language + 3;
}

static JSValue
change_case(JSContext *ctx, JSValueConst string, int language, int to_lower) {
  return ask(ctx, to_lower ? op_lower : op_upper, language - 3, string);
}

static const JSLocaleCallbacks callbacks = {
  .number_toLocaleString = number_to_locale_string,
  .date_toLocaleString = date_to_locale_string,
  .string_localeCompare = string_locale_compare,
  .bigint_toLocaleString = number_to_locale_string,
  .get_string_locale_lang = language_of,
  .string_change_case = change_case,
};

// The local time of a Date is the host's too: the C library knows no time zone here.

static int64_t
offset(int op, int64_t time) {
  int64_t seconds = time / 1000 - (time % 1000 < 0);
  int answer = orivon_intl(op, (int) (seconds >> 32), (void *) (uintptr_t) (uint32_t) seconds, 0, NULL, 0);
  return answer < 0 ? 0 : (int64_t) (answer - offset_base) * 1000;
}

static int64_t
offset_at(int64_t utc) {
  return offset(op_offset, utc);
}

static int64_t
offset_of_local(int64_t local) {
  return offset(op_local_offset, local);
}

static JSValue
zone_name(JSContext *ctx, int64_t utc) {
  JSValue time = JS_NewInt64(ctx, utc), text = JS_ToString(ctx, time);
  JS_FreeValue(ctx, time);
  if (JS_IsException(text)) return text;
  JSValue name = ask(ctx, op_zone_name, 0, text);
  JS_FreeValue(ctx, text);
  return name;
}

static const JSLocalTimeFuncs local_time = {offset_at, offset_of_local, zone_name};

static int
on_context(JSContext *ctx) {
  // Asked once: what the host has does not change.
  static int functions = -1;
  if (functions < 0) {
    long long answer = orivon_syscall(host_functions, 0, 0, 0, 0, 0, 0);
    functions = answer < 0 ? 0 : (int) answer;
  }
  if ((functions & host_has_intl) == 0) return 0;

  JSRuntime *rt = JS_GetRuntime(ctx);
  if (!JS_IsRegisteredClass(rt, handle_class_id)) {
    if (JS_NewClass(rt, handle_class_id, &handle_class) < 0 || JS_NewClass(rt, object_class_id, &object_class) < 0) return -1;
  }

  JSValue global = JS_GetGlobalObject(ctx);
  int err = JS_DefineLazyPropertyStr(ctx, global, "Intl", make_intl, JS_PROP_CONFIGURABLE | JS_PROP_WRITABLE);
  JS_FreeValue(ctx, global);
  if (err < 0) return -1;
  JS_SetLocaleCallbacks(ctx, &callbacks);
  JS_SetLocalTimeFuncs(&local_time);
  return 0;
}

__attribute__((constructor)) static void
intl_register(void) {
  JS_NewClassID(&handle_class_id);
  JS_NewClassID(&object_class_id);
  JS_SetNewContextFunc(on_context);
}
