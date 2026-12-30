// build: fork
// flags: -lffi
// limit: 60
// A signal that waits when a function is called through libffi: its handler's jump or fork happens before the function
// runs, and the function is then called once, or not at all.
// covers: f:fork f:getppid f:kill f:siglongjmp
#include <ffi.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static sigjmp_buf out;
static volatile int calls, mode, child = -1;

static void handler (int s)
{
  (void)s;
  if (mode) siglongjmp (out, 1);
  child = fork ();
}

static int target (int x) { calls++; return x + 1; }

// The child's signal is sent before this returns, and no call is made until then: it waits for the next one.
static volatile int *sent;
static void send (void)
{
  *sent = 0;
  if (!fork ()) { kill (getppid (), SIGUSR1); *sent = 1; _exit (0); }
}
static void compute (void) { while (!*sent); }

static int call (void)
{
  ffi_cif cif;
  ffi_type *types[1] = { &ffi_type_sint };
  int in = 41, *values[1] = { &in };
  ffi_arg result = 0;
  ffi_prep_cif (&cif, FFI_DEFAULT_ABI, 1, &ffi_type_sint, types);
  ffi_call (&cif, FFI_FN (target), &result, (void **)values);
  return (int)result;
}

int main (void)
{
  setvbuf (stdout, 0, _IOLBF, 0);
  sent = mmap (0, sizeof *sent, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  signal (SIGUSR1, handler);
  mode = 1;
  if (!sigsetjmp (out, 1)) {
    send ();
    compute ();
    call ();
    printf ("returned\n");
  }
  printf ("jumped, calls %d\n", calls);
  wait (0);
  int first = call ();
  printf ("then %d, calls %d\n", first, calls);

  mode = 0;
  calls = 0;
  send ();
  compute ();
  int got = call ();
  if (child == 0) _exit (got == 42 && calls == 1 ? 0 : 1);
  int status = 0;
  waitpid (child, &status, 0);
  printf ("after a fork %d, calls %d, child %d\n", got, calls, WIFEXITED (status) ? WEXITSTATUS (status) : -1);
  return 0;
}
