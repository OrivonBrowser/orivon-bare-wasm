/* <fpu_control.h>, the header of glibc that sets the control word of the floating-point unit. WebAssembly has none:
 * doubles are computed in double precision, rounded to nearest. So, as on arm64 and other processors without x87
 * precision, there is no _FPU_EXTENDED or _FPU_DOUBLE to set, reading answers the default and writing changes nothing. */
#ifndef _FPU_CONTROL_H
#define _FPU_CONTROL_H 1

typedef unsigned int fpu_control_t;

#define _FPU_DEFAULT 0
#define _FPU_IEEE _FPU_DEFAULT
#define _FPU_GETCW(cw) ((cw) = _FPU_DEFAULT)
#define _FPU_SETCW(cw) ((void) (cw))

#endif
