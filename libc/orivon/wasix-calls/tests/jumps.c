// stack_checkpoint and stack_restore by hand: the call returns again with the value given, from deeper in the stack.
// linux: no, these are WASIX's own calls (asyncify)
// build: fork
// covers: w:stack_checkpoint w:stack_restore
#include "w.h"
#include <wasi/api_wasix.h>

static __wasi_stack_snapshot_t snap; static uint64_t val; static int times, depth_reached;
static void deep (int d) {
  volatile char pad[256]; pad[0] = d; depth_reached = d;
  if (d == 20) { w_stack_restore(P(&snap), 1000 + times); CHKT("restore never returns", 0); }
  deep(d + 1); CHKT("never back", pad[0] == 0);
}

int main (void) {
  volatile int local = 5;
  val = 99;
  int e = w_stack_checkpoint(P(&snap), P(&val));
  CHK("checkpoint", e, 0);
  if (times == 0) CHK("first return is 0", val, 0);
  else CHK("later returns give the value", val, 1000 + times);
  CHK("locals kept", local, 5);
  if (times++ < 3) deep(0);
  CHK("returned four times", times, 4); CHK("went deep", depth_reached, 20);
  __wasi_stack_snapshot_t other; uint64_t v2 = 0;
  CHKF("snapshot past end", w_stack_checkpoint(BADP, P(&v2)));
  CHKF("result past end", w_stack_checkpoint(P(&other), BADP));
  // Restoring with 0 returns from the checkpoint again, with what the reference gives: 0 or 1.
  static volatile int restored; CHK("checkpoint again", w_stack_checkpoint(P(&other), P(&v2)), 0);
  if (restored++ == 0) w_stack_restore(P(&other), 0);
  CHKT("back after 0", restored == 2 && (v2 == 0 || v2 == 1));
  done(); return 0;
}
