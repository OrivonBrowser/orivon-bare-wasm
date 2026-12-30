// dladdr, dl_iterate_phdr, dlinfo and RTLD_NEXT, over what the host says this thread has placed. Each module is kept
// once, so that the names and link_map entries handed out stay where they are.
#define _GNU_SOURCE
#include "orivon_any.h"
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <link.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int __orivon_host_has(int bit);

#define HOST(name) __attribute__((import_module("orivon_32v1"), import_name(name)))
HOST("dl_modules") int __orivon_dl_modules(void *buffer, int length);
HOST("dl_address") int __orivon_dl_address(const void *address, const void *limit, uint32_t out[2], char *name, int length);
HOST("dl_close") int __orivon_dl_close(int handle, void (*finalize)(int));
HOST("dl_next") int __orivon_dl_next(const void *caller, const char *name, int length, void **symbol);

// Where a program linked statically keeps its data. One that loads libraries is told instead, and has no such names.
#ifdef __PIC__
#define DATA_START ((void *)0x10000)
#define DATA_END   ((void *)0)
#define HEAP_START ((uintptr_t)0)
#else
extern char __global_base, __data_end, __heap_base;
#define DATA_START ((void *)&__global_base)
#define DATA_END   ((void *)&__data_end)
#define HEAP_START ((uintptr_t)&__heap_base)
#endif
extern void __dl_seterr(const char *, ...);

struct record { uint32_t size, handle, memory_base, memory_size, table_base, table_size, tls, runs, words[]; };

static const char *path_of(const struct record *record) { return (const char *)(record->words + 2 * record->runs); }

struct module {
  struct link_map map;
  uint32_t handle;
  Elf32_Phdr *phdr;
  int headers;
  struct module *next;
};

struct symbol_name { struct symbol_name *next; char text[]; };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void __orivon_modules_atfork(int who) {
  if (who < 0) pthread_mutex_lock(&lock);
  else if (!who) pthread_mutex_unlock(&lock);
  else lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
}
static struct module *first, *last;
static struct symbol_name *names;
static unsigned long long count, gone;

// The host's records, in memory the caller frees.
static struct record *records(int *length) {
  int size = 1024;
  // A host without these knows of no module, as a program with nothing loaded.
  if (!__orivon_host_has(4)) { *length = 0; return malloc(1); }
  for (;;) {
    void *buffer = malloc(size);
    if (!buffer) return 0;
    int needed = __orivon_dl_modules(buffer, size);
    if (needed <= size) { *length = needed; return buffer; }
    free(buffer);
    size = needed;
  }
}

#define EACH(record, list, length) \
  for (const struct record *record = list; (char *)record < (char *)(list) + (length); record = (const struct record *)((char *)record + record->size))

static const char *main_name(void) { return program_invocation_name ? program_invocation_name : ""; }

static struct module *known(uint32_t handle) {
  for (struct module *module = first; module; module = module->next)
    if (module->handle == handle) return module;
  return 0;
}

static struct module *add(const struct record *record) {
  struct module *module = calloc(1, sizeof *module);
  char *name = strdup(path_of(record));
  if (!module || !name) { free(module); free(name); return 0; }
  module->handle = record->handle;
  module->map.l_addr = record->memory_base;
  module->map.l_name = name;
  module->map.l_prev = last ? &last->map : 0;
  if (last) { last->map.l_next = &module->map; last->next = module; } else first = module;
  last = module;
  count++;
  return module;
}

// The segments of a module: its data, its own table slots, and each further run of slots taken for its functions. They
// are laid again when there are more, and the old ones are left for whoever still holds them.
static void segments(struct module *module, const struct record *record) {
  int headers = 2 + record->runs;
  if (headers == module->headers) return;
  Elf32_Phdr *phdr = calloc(headers, sizeof *phdr);
  if (!phdr) return;
  uint32_t base = module->map.l_addr, size = record->memory_size;
  // A program linked statically has its data below the heap, and its addresses are not moved.
  if (!size && record->handle == 1) size = HEAP_START;
  phdr[0] = (Elf32_Phdr){ .p_type = PT_LOAD, .p_flags = PF_R | PF_W, .p_memsz = size, .p_filesz = size, .p_align = 16 };
  for (int i = 1; i < headers; i++) {
    uint32_t first = i == 1 ? record->table_base : record->words[2 * (i - 2)];
    uint32_t count = i == 1 ? record->table_size : record->words[2 * (i - 2) + 1];
    phdr[i] = (Elf32_Phdr){ .p_type = PT_LOAD, .p_flags = PF_R | PF_X, .p_vaddr = first - base, .p_paddr = first - base,
      .p_memsz = count, .p_filesz = count, .p_align = 1 };
  }
  module->phdr = phdr;
  module->headers = headers;
}

// Forgets the modules that are closed: what was handed out of them ends with them.
static void forget(const struct record *list, int length) {
  struct module *next, *before = 0;
  for (struct module *module = first; module; module = next) {
    int there = 0;
    next = module->next;
    EACH(record, list, length) if (record->handle == module->handle) { there = 1; break; }
    if (there) { before = module; continue; }
    if (before) before->next = next; else first = next;
    if (module->map.l_prev) module->map.l_prev->l_next = module->map.l_next;
    if (module->map.l_next) module->map.l_next->l_prev = module->map.l_prev;
    if (last == module) last = before;
    free(module->phdr); free(module->map.l_name); free(module);
    gone++;
  }
}

// Brings the kept modules level with what the host has; returns its records, which carry this thread's addresses.
static struct record *refresh(int *length) {
  struct record *list = records(length);
  if (!list) return 0;
  pthread_mutex_lock(&lock);
  forget(list, *length);
  EACH(record, list, *length) {
    struct module *module = known(record->handle);
    if (!module) module = add(record);
    if (module) segments(module, record);
  }
  pthread_mutex_unlock(&lock);
  return list;
}

static const char *keep(const char *text) {
  pthread_mutex_lock(&lock);
  struct symbol_name *name = names;
  while (name && strcmp(name->text, text)) name = name->next;
  if (!name && (name = malloc(sizeof *name + strlen(text) + 1))) {
    strcpy(name->text, text);
    name->next = names;
    names = name;
  }
  pthread_mutex_unlock(&lock);
  return name ? name->text : 0;
}

int dladdr(const void *address, Dl_info *info) {
  uint32_t found[2];
  char symbol[1024];
  if (!__orivon_host_has(4) || !__orivon_dl_address(address, DATA_END, found, symbol, sizeof symbol)) return 0;
  int length;
  struct record *list = refresh(&length);
  if (!list) return 0;
  free(list);
  struct module *module = known(found[0]);
  if (!module) return 0;
  int main = module->handle == 1;
  info->dli_fname = main && !*module->map.l_name ? main_name() : module->map.l_name;
  info->dli_fbase = module->map.l_addr ? (void *)module->map.l_addr : DATA_START;
  info->dli_sname = *symbol ? keep(symbol) : 0;
  info->dli_saddr = *symbol ? (void *)found[1] : 0;
  return 1;
}

int dladdr1(const void *address, Dl_info *info, void **extra, int flags) {
  static __thread Elf32_Sym symbol;
  if (!dladdr(address, info)) return 0;
  struct module *module = 0;
  for (struct module *each = first; each; each = each->next)
    if ((uintptr_t)info->dli_fbase == each->map.l_addr) module = each;
  if (flags == RTLD_DL_LINKMAP) *extra = module ? &module->map : &first->map;
  if (flags == RTLD_DL_SYMENT) {
    symbol = (Elf32_Sym){ .st_value = info->dli_saddr ? (uintptr_t)info->dli_saddr - (uintptr_t)info->dli_fbase : 0 };
    *extra = info->dli_sname ? &symbol : 0;
  }
  return 1;
}

int dl_iterate_phdr(int (*callback)(struct dl_phdr_info *, size_t, void *), void *data) {
  int length, result = 0;
  struct record *list = refresh(&length);
  if (!list) return 0;
  EACH(record, list, length) {
    struct module *module = known(record->handle);
    if (!module) continue;
    struct dl_phdr_info info = {
      .dlpi_addr = module->map.l_addr, .dlpi_name = module->map.l_name, .dlpi_phdr = module->phdr, .dlpi_phnum = module->headers,
      .dlpi_adds = count, .dlpi_subs = gone, .dlpi_tls_modid = record->tls ? record->handle : 0, .dlpi_tls_data = (void *)record->tls,
    };
    if ((result = ORIVON_CALL("ipip", callback, ((long long[]){ORIVON_WORD(&info), sizeof info, ORIVON_WORD(data)}), &info, sizeof info, data))) break;
  }
  free(list);
  return result;
}

int dlinfo(void *handle, int request, void *info) {
  int length;
  struct record *list = refresh(&length);
  if (!list) return -1;
  free(list);
  struct module *module = known((uint32_t)(uintptr_t)handle);
  if (!module) { __dl_seterr("Invalid library handle %p", handle); return -1; }
  if (request == RTLD_DI_LINKMAP) *(struct link_map **)info = &module->map;
  else if (request == RTLD_DI_LMID) *(Lmid_t *)info = LM_ID_BASE;
  else if (request == RTLD_DI_ORIGIN) {
    const char *path = *module->map.l_name ? module->map.l_name : main_name();
    const char *slash = strrchr(path, '/');
    size_t size = slash ? (slash == path ? 1 : slash - path) : 1;
    memcpy(info, slash ? path : ".", size);
    ((char *)info)[size] = 0;
  } else { __dl_seterr("Unsupported request %d", request); return -1; }
  return 0;
}

// Symbol versions do not exist in a wasm module: the name is what is looked up.
void *dlvsym(void *restrict handle, const char *restrict name, const char *restrict version) {
  return dlsym(handle, name);
}

void *__orivon_dlsym_next(void *handle, const char *name) {
  void *symbol = 0;
  // The host asks which module the caller's address is in, and looks in the ones placed after it.
  if (!__orivon_host_has(4) || __orivon_dl_next((char *)handle - 0x80000000u, name, strlen(name), &symbol)) {
    __dl_seterr("Symbol not found: %s", name);
    return 0;
  }
  return symbol;
}

void __orivon_run_atexit(void *dso, _Bool (*inside)(const void *, const void *), const void *library);
void __orivon_forget_keys(_Bool (*inside)(const void *, const void *), const void *library);

// Whether the function at that slot of the table is one of the module's.
static _Bool inside(const void *library, const void *function) {
  const struct record *record = library;
  uint32_t slot = (uint32_t)(uintptr_t)function;
  if (slot - record->table_base < record->table_size) return 1;
  for (uint32_t i = 0; i < record->runs; i++) if (slot - record->words[2 * i] < record->words[2 * i + 1]) return 1;
  return 0;
}

// The host's word that a library is about to go, in the thread that closes it: its destructors run while it is all there.
static void finalize(int handle) {
  int length;
  struct record *list = records(&length);
  if (!list) return;
  EACH(record, list, length) {
    if (record->handle != (uint32_t)handle) continue;
    __orivon_run_atexit((void *)record->memory_base, inside, record);
    __orivon_forget_keys(inside, record);
    break;
  }
  free(list);
}

// 0 done, -1 no open library, 1 a host that lets go of none.
int __orivon_dlclose(void *handle) {
  if (!__orivon_host_has(128)) return 1;
  if (__orivon_dl_close((int)(uintptr_t)handle, finalize)) return -1;
  // What was kept of modules that are gone: an address of theirs is another one's soon.
  int length;
  if (first) free(refresh(&length));
  return 0;
}
