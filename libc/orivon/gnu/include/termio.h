/* System V's terminals: struct termio and termios. */
#include <termios.h>
#include <sys/ioctl.h>
#ifndef __orivon_termio
#define __orivon_termio
#define NCC 8
struct termio {
	unsigned short c_iflag, c_oflag, c_cflag, c_lflag;
	unsigned char c_line, c_cc[NCC];
};
#endif
