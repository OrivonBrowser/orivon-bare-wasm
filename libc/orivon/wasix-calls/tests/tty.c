// The terminal's state read and set by hand.
// linux: no, these are WASIX's own calls
// host: --tty
// covers: w:tty_get w:tty_set
#include "w.h"
#include <wasi/api_wasix.h>

int main (void) {
  __wasi_tty_t t, u; memset(&t, 0xee, sizeof t);
  CHK("tty_get", w_tty_get(P(&t)), 0); CHKT("stdin is a terminal", t.stdin_tty && t.stdout_tty && t.stderr_tty);
  CHKT("has a size", t.cols > 0 && t.rows > 0);
  CHK("echo on", t.echo, 1); CHK("line mode on", t.line_buffered, 1);
  u = t; u.echo = 0; u.line_buffered = 0; CHK("tty_set", w_tty_set(P(&u)), 0);
  memset(&u, 0xee, sizeof u); w_tty_get(P(&u)); CHK("echo off", u.echo, 0); CHK("raw", u.line_buffered, 0);
  u.echo = 1; u.line_buffered = 1; CHK("set back", w_tty_set(P(&u)), 0); w_tty_get(P(&u)); CHK("echo on again", u.echo, 1); CHK("cooked", u.line_buffered, 1);
  CHKF("get past end", w_tty_get(BADP)); CHKF("set past end", w_tty_set(BADP));
  done(); return 0;
}
