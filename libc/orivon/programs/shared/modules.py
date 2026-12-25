# Writes a C file that answers dlopen and dlsym for modules linked into the program: the fork build loads no libraries.
# Arguments: <out.c> <nm> <name>=<object>,<object> ...
import subprocess
import sys

out, nm, modules = sys.argv[1], sys.argv[2], [a.split('=', 1) for a in sys.argv[3:]]
decls, rows = [], []
for name, objects in modules:
    for obj in objects.split(','):
        for line in subprocess.check_output([nm, '--defined-only', '-g', obj], text=True).splitlines():
            parts = line.split()
            if len(parts) != 3 or parts[1] != 'T':
                continue
            symbol, plain = parts[2], parts[2]
            # Every module has these two, so each is compiled under its own name.
            if symbol.startswith(name + '_') and symbol.endswith(('Pg_magic_func', '_PG_init')):
                plain = symbol[len(name) + 1:]
            rows.append('  {"%s", "%s", f%d},' % (name, plain, len(decls)))
            decls.append('extern void f%d(void) __asm__("%s");' % (len(decls), symbol))

text = ['#include <string.h>', '#include <stddef.h>'] + decls
text.append('static const struct { const char *module, *name; void (*at)(void); } table[] = {')
text += rows
text.append('};')
text.append('''static const char *said;
void *__wrap_dlopen(const char *path, int mode) {
  const char *slash = strrchr(path, '/'), *base = slash ? slash + 1 : path;
  size_t n = strcspn(base, ".");
  for (size_t i = 0; i < sizeof table / sizeof *table; i++)
    if (strlen(table[i].module) == n && !memcmp(table[i].module, base, n)) return (void *)table[i].module;
  said = "no such module is linked in";
  return NULL;
}
void *__wrap_dlsym(void *handle, const char *name) {
  for (size_t i = 0; i < sizeof table / sizeof *table; i++)
    if (!strcmp(table[i].module, handle) && !strcmp(table[i].name, name)) return (void *)table[i].at;
  said = "no such symbol";
  return NULL;
}
/* libpq refuses to run in a server, where a second copy of the functions it shares with the server would answer it
   (link-canary.c). The copy linked in here has names of its own, so the server's libpq is told it is a client. */
int libpq_link_canary(void) { return 1; }
int __wrap_dlclose(void *handle) { return 0; }
char *__wrap_dlerror(void) { const char *was = said; said = NULL; return (char *)was; }''')
open(out, 'w').write('\n'.join(text) + '\n')
