// Several stacks in one thread, closures, calls by type and the signature of a function, each by hand.
// linux: no, these are WASIX's own calls; errnos from wasix/context.h, closure.h, reflection.h and call_dynamic.h
// covers: w:context_create w:context_switch w:context_destroy w:closure_allocate w:closure_prepare w:closure_free
// covers: w:reflect_signature w:call_dynamic
#include "w.h"
#include <signal.h>
#include <wasi/api_wasix.h>

static uint32_t n;
#define FP(f) ((int32_t)(uintptr_t)(f))
static int order[16], norder; static void note (int v) { order[norder++] = v; }
static uint64_t a_id, b_id;
static void ctx_a (void) { note(1); CHK("to main", w_context_switch(0), 0); note(3); w_context_switch(0); }
static void ctx_b (void) { note(2); CHK("self", w_context_switch(b_id), 0); w_context_switch(a_id); note(4); w_context_switch(0); }
static void on (int s) { int e = w_context_switch(a_id); CHK("switch in a handler", e, ERR(NOTSUP)); (void)s; }

static void contexts (void) {
  CHK("create a", w_context_create(P(&a_id), FP(ctx_a)), 0); CHK("create b", w_context_create(P(&b_id), FP(ctx_b)), 0);
  CHKT("two ids, not main", a_id != b_id && a_id != 0 && b_id != 0);
  CHK("switch a", w_context_switch(a_id), 0); CHK("switch b", w_context_switch(b_id), 0);
  CHKT("order", norder == 3 && order[0] == 1 && order[1] == 2 && order[2] == 3);
  CHK("switch b again", w_context_switch(b_id), 0); CHK("fourth", norder, 4);
  CHK("main to main", w_context_switch(0), 0);
  CHKF("create result past end", w_context_create(BADP, FP(ctx_a)));
  CHK("create of no function", w_context_create(P(&a_id), 100000), ERR(INVAL));
  CHK("switch unknown", w_context_switch(9999), ERR(INVAL));
  CHK("destroy main", w_context_destroy(0), ERR(INVAL));
  CHK("destroy a", w_context_destroy(a_id), 0); CHK("switch a destroyed", w_context_switch(a_id), ERR(INVAL));
  CHK("destroy twice", w_context_destroy(a_id), 0);
  signal(SIGUSR1, on); uint64_t c; w_context_create(P(&c), FP(ctx_b)); a_id = c; raise(SIGUSR1);
  w_context_destroy(c); w_context_destroy(b_id);
  uint64_t many[200]; for (int i = 0; i < 200; i++) CHK("many", w_context_create(P(&many[i]), FP(ctx_a)), 0);
  for (int i = 0; i < 200; i++) CHK("many destroyed", w_context_destroy(many[i]), 0);
}

static int got_a; static long long got_b; static void *got_ud;
static void backing (uint8_t *args, uint8_t *results, void *ud) {
  memcpy(&got_a, args, 4); memcpy(&got_b, args + 4, 8); got_ud = ud; int r = got_a * 2 + (int)got_b; memcpy(results, &r, 4);
}
static int addsub (int x, long long y) { return x - (int)y; }
static double mix (float f, double d) { return f + d; }
static void nothing (void) {}
static int ud_value = 77;

static void closures (void) {
  uint32_t c = 0; uint8_t at[2] = {0, 1}, rt[1] = {0};
  CHK("allocate", w_closure_allocate(P(&c)), 0); CHKT("a slot", c != 0); CHKF("allocate result past end", w_closure_allocate(BADP));
  CHK("prepare", w_closure_prepare(FP(backing), c, P(at), 2, P(rt), 1, P(&ud_value)), 0);
  int (*f) (int, long long) = (int (*) (int, long long))(uintptr_t)c;
  CHK("call it", f(20, 2), 42); CHK("arg a", got_a, 20); CHK("arg b", got_b, 2); CHKT("user data", got_ud == &ud_value);
  uint32_t c2; w_closure_allocate(P(&c2)); CHKT("another slot", c2 != c);
  CHK("prepare with bad type", w_closure_prepare(FP(backing), c2, P((uint8_t[]){9}), 1, P(rt), 1, 0), ERR(INVAL));
  CHK("prepare no slot", w_closure_prepare(FP(backing), 100000, P(at), 2, P(rt), 1, 0), ERR(INVAL));
  // As under Wasmer, the backing function is only looked at when the closure is called.
  { int e = w_closure_prepare(100000, c2, P(at), 2, P(rt), 1, 0); CHKT("prepare with no backing", e == 0 || e == ERR(INVAL)); }
  CHKF("types past end", w_closure_prepare(FP(backing), c2, BADP, 2, P(rt), 1, 0));
  CHK("free", w_closure_free(c), 0); CHK("free c2", w_closure_free(c2), 0); { int e = w_closure_free(100000); CHKT("free unknown", e == 0 || e == ERR(INVAL)); }
}

static void reflect (void) {
  uint8_t at[4], rt[4]; struct { uint8_t cacheable; uint8_t pad; uint16_t args, results; } r;
  memset(at, 9, sizeof at);
  CHK("reflect", w_reflect_signature(FP(addsub), P(at), 4, P(rt), 4, P(&r)), 0);
  CHK("args", r.args, 2); CHK("results", r.results, 1); CHK("i32", at[0], 0); CHK("i64", at[1], 1); CHK("rest kept", at[2], 9); CHK("result i32", rt[0], 0);
  CHK("reflect float", w_reflect_signature(FP(mix), P(at), 4, P(rt), 4, P(&r)), 0); CHKT("f32 f64 -> f64", at[0] == 2 && at[1] == 3 && rt[0] == 3);
  CHK("reflect void", w_reflect_signature(FP(nothing), 0, 0, 0, 0, P(&r)), 0); CHKT("empty", r.args == 0 && r.results == 0);
  memset(at, 9, 4); CHK("too small", w_reflect_signature(FP(addsub), P(at), 1, P(rt), 4, P(&r)), ERR(OVERFLOW)); CHKT("untouched", at[0] == 9); CHK("still says", r.args, 2);
  CHK("no results room", w_reflect_signature(FP(addsub), P(at), 4, P(rt), 0, P(&r)), ERR(OVERFLOW));
  CHK("no function", w_reflect_signature(100000, P(at), 4, P(rt), 4, P(&r)), ERR(INVAL));
  CHK("index 0", w_reflect_signature(0, P(at), 4, P(rt), 4, P(&r)), ERR(INVAL));
  CHKF("result past end", w_reflect_signature(FP(addsub), P(at), 4, P(rt), 4, BADP));
  CHKF("types past end", w_reflect_signature(FP(addsub), BADP, 4, P(rt), 4, P(&r)));
}

static void dynamic (void) {
  uint8_t vals[12]; int x = 50; long long y = 8; memcpy(vals, &x, 4); memcpy(vals + 4, &y, 8); int res = 0;
  CHK("call_dynamic strict", w_call_dynamic(FP(addsub), P(vals), 12, P(&res), 4, 1), 0); CHK("42", res, 42);
  CHK("strict wrong length", w_call_dynamic(FP(addsub), P(vals), 8, P(&res), 4, 1), ERR(INVAL));
  CHK("strict wrong result length", w_call_dynamic(FP(addsub), P(vals), 12, P(&res), 8, 1), ERR(INVAL));
  res = 0; CHK("loose: missing bytes are zero", w_call_dynamic(FP(addsub), P(vals), 4, P(&res), 4, 0), 0); CHK("50", res, 50);
  res = 0; CHK("loose extra", w_call_dynamic(FP(addsub), P(vals), 12, P(&res), 4, 0), 0); CHK("42 again", res, 42);
  CHK("no function", w_call_dynamic(100000, P(vals), 12, P(&res), 4, 0), ERR(INVAL));
  CHK("void", w_call_dynamic(FP(nothing), 0, 0, 0, 0, 1), 0);
  CHKF("values past end", w_call_dynamic(FP(addsub), BADP, 12, P(&res), 4, 0));
  CHKF("results past end", w_call_dynamic(FP(addsub), P(vals), 12, BADP, 4, 0));
}

int main (void) { contexts(); closures(); reflect(); dynamic(); done(); return 0; }
