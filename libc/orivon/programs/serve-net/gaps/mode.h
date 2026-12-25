/* GAPS: the library's file type bits are not Linux's yet. For BusyBox's mode_string.c alone, which does not compile
   with them; no applet built here calls it. */
#include <fcntl.h>
#include <sys/stat.h>
#undef S_IFIFO
#undef S_IFSOCK
#define S_IFIFO 0010000
#define S_IFSOCK 0140000
