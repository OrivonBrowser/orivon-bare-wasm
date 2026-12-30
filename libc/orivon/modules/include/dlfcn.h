#ifndef _DLFCN_H
#define _DLFCN_H

#ifdef __cplusplus
extern "C" {
#endif

#include <features.h>
#include <wasi/api.h>

#define RTLD_LAZY     __WASI_DL_FLAGS_LAZY
#define RTLD_NOW      __WASI_DL_FLAGS_NOW
#define RTLD_NOLOAD   __WASI_DL_FLAGS_NOLOAD
#define RTLD_NODELETE __WASI_DL_FLAGS_NODELETE
#define RTLD_GLOBAL   __WASI_DL_FLAGS_GLOBAL
#define RTLD_LOCAL    0
#if defined(_GNU_SOURCE)
#define RTLD_DEEPBIND __WASI_DL_FLAGS_DEEPBIND
#endif
#define RTLD_BINDING_MASK (RTLD_LAZY | RTLD_NOW)

#define RTLD_DEFAULT ((void *)0)

int    dlclose(void *);
char  *dlerror(void);
void  *dlopen(const char *, int);
void  *dlsym(void *__restrict, const char *__restrict);

#if defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
// The next definition after the module that asks: an address in that module's own data, moved out of the range of handles.
extern char __dso_handle[] __attribute__((__visibility__("hidden")));
#define RTLD_NEXT ((void *)(__dso_handle + 0x80000000u))

typedef struct {
  const char *dli_fname;
  void *dli_fbase;
  const char *dli_sname;
  void *dli_saddr;
} Dl_info;
int dladdr(const void *, Dl_info *);
int dladdr1(const void *, Dl_info *, void **, int);
int dlinfo(void *, int, void *);
void *dlvsym(void *__restrict, const char *__restrict, const char *__restrict);

#define RTLD_DL_SYMENT  1
#define RTLD_DL_LINKMAP 2

#define RTLD_DI_LMID    1
#define RTLD_DI_LINKMAP 2
#define RTLD_DI_ORIGIN  6
typedef long Lmid_t;
#define LM_ID_BASE 0
#endif

#if _REDIR_TIME64
__REDIR(dlsym, __dlsym_time64);
#endif

#ifdef __cplusplus
}
#endif

#endif
