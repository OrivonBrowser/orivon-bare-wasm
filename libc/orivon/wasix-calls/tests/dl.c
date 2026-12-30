// dlopen, dlsym and dl_invalid_handle by hand, with a library of the test's own.
// linux: no, these are WASIX's own calls; errnos from their descriptions and dlopen's
// build: pic
// lib: plug
// covers: w:dlopen w:dlsym w:dl_invalid_handle
#ifdef LIB_plug
int plug_value = 33;
int plug_add (int a, int b) { return a + b; }
#else
#include "w.h"
#include <wasi/api_wasix.h>

static uint32_t h, sym; static char err[512];
#define S(x) P(x), (int32_t)strlen(x)
static int opn (const char *p, int flags, uint32_t *out) { err[0] = 0; return w_dlopen(S(p), flags, P(err), sizeof err, 0, 0, P(out)); }
static int look (uint32_t handle, const char *name, uint32_t *out) { err[0] = 0; return w_dlsym(handle, S(name), P(err), sizeof err, P(out)); }

int main (void) {
  CHK("open", opn("./plug.so", __WASI_DL_FLAGS_NOW, &h), 0); CHKT("a handle", h != 0);
  CHK("valid", w_dl_invalid_handle(h), 0);
  CHK("sym add", look(h, "plug_add", &sym), 0);
  int (*add) (int, int) = (int (*) (int, int))(uintptr_t)sym; CHK("call it", add(20, 22), 42);
  uint32_t data = 0; CHK("sym data", look(h, "plug_value", &data), 0); CHK("value", *(int *)(uintptr_t)data, 33);
  CHKT("no such symbol", look(h, "nothing_here", &sym) != 0); CHKT("says why", strlen(err) > 0);
  uint32_t h2 = 0; CHK("open again", opn("./plug.so", __WASI_DL_FLAGS_NOW, &h2), 0); CHK("the same handle", h2, h);
  CHKT("open missing", opn("./nothing.so", __WASI_DL_FLAGS_NOW, &h2) != 0); CHKT("missing says why", strlen(err) > 0);
  CHKT("open not wasm", opn("./dl.expected.not", __WASI_DL_FLAGS_NOW, &h2) != 0);
  CHK("noload of an open one", opn("./plug.so", __WASI_DL_FLAGS_NOLOAD, &h2), 0);
  CHKT("noload of a closed one", opn("./other.so", __WASI_DL_FLAGS_NOLOAD, &h2) != 0);
  CHKT("bad handle", w_dl_invalid_handle(9999) != 0); CHKT("handle 0", w_dl_invalid_handle(0) != 0);
  CHKT("sym on a bad handle", look(9999, "plug_add", &sym) != 0);
  char tiny[1]; CHKT("tiny error buffer", w_dlopen(S("./nothing.so"), 2, P(tiny), 1, 0, 0, P(&h2)) != 0);
  CHKF("path past end", w_dlopen(BADP, 5, 2, P(err), sizeof err, 0, 0, P(&h2)));
  CHKF("handle past end", w_dlopen(S("./plug.so"), 2, P(err), sizeof err, 0, 0, BADP));
  CHKF("symbol past end", w_dlsym(h, BADP, 4, P(err), sizeof err, P(&sym)));
  CHKF("symbol result past end", w_dlsym(h, S("plug_add"), P(err), sizeof err, BADP));
  CHK("still works", look(h, "plug_add", &sym), 0);
  done(); return 0;
}
#endif
