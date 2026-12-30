// The parts of syscall(2): each reads the arguments of the numbers it knows, as the program passed them, and answers -1
// with errno as the library does. A part answers 0 when the number is not one of its own.
#include <stdarg.h>

#define NEXT(type) va_arg(*ap, type)

hidden long __orivon_syscall_list(long number, va_list *ap);
hidden int __orivon_sys_bad(long number, va_list *ap);
hidden long __orivon_sys_futex(va_list *ap);
hidden int __orivon_sys_files(long number, va_list *ap, long *result);
hidden int __orivon_sys_paths(long number, va_list *ap, long *result);
hidden int __orivon_sys_process(long number, va_list *ap, long *result);
hidden int __orivon_sys_signals(long number, va_list *ap, long *result);
hidden int __orivon_sys_memory(long number, va_list *ap, long *result);
hidden int __orivon_sys_sockets(long number, va_list *ap, long *result);
