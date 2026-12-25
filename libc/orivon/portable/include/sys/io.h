/* <sys/io.h>: the input and output ports of an x86 computer. There are none here: asking for them is refused as Linux refuses
 * an ordinary user, and touching one without them ends the program with SIGSEGV, as it does there. */
#ifndef _SYS_IO_H
#define _SYS_IO_H
#include <features.h>
#include <signal.h>
#ifdef __cplusplus
extern "C" {
#endif
int iopl(int);
int ioperm(unsigned long, unsigned long, int);
static __inline__ void __orivon_port(void) { raise(SIGSEGV); }
static __inline__ unsigned char inb(unsigned short port) { (void)port; __orivon_port(); return 0xff; }
static __inline__ unsigned short inw(unsigned short port) { (void)port; __orivon_port(); return 0xffff; }
static __inline__ unsigned int inl(unsigned short port) { (void)port; __orivon_port(); return 0xffffffffu; }
static __inline__ void outb(unsigned char value, unsigned short port) { (void)value; (void)port; __orivon_port(); }
static __inline__ void outw(unsigned short value, unsigned short port) { (void)value; (void)port; __orivon_port(); }
static __inline__ void outl(unsigned int value, unsigned short port) { (void)value; (void)port; __orivon_port(); }
#define inb_p inb
#define outb_p outb
#ifdef __cplusplus
}
#endif
#endif
