// error and error_at_line, and a backtrace, which has no frame to show here.
#include "orivon_any.h"
#include <error.h>
#include <execinfo.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

extern char *__progname_full;

__attribute__((__weak__)) void (*error_print_progname)(void);
__attribute__((__weak__)) unsigned int error_message_count;
__attribute__((__weak__)) int error_one_per_line;

static void print_progname(void)
{
	void (*print)(void) = error_print_progname;
	(__orivon_is(ORIVON_ANY(print), "v") ? print() : (void)__orivon_call_as(ORIVON_ANY(print), "v", 0));
}

static void report(int status, int code, const char *file, unsigned int line, const char *format, va_list args)
{
	fflush(stdout);
	if (error_print_progname) print_progname();
	else fprintf(stderr, file ? "%s:" : "%s: ", __progname_full);
	if (file) fprintf(stderr, "%s:%u: ", file, line);
	vfprintf(stderr, format, args);
	if (code) fprintf(stderr, ": %s", strerror(code));
	putc('\n', stderr);
	fflush(stderr);
	error_message_count++;
	if (status) exit(status);
}

__attribute__((__weak__)) void error(int status, int code, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	report(status, code, 0, 0, format, args);
	va_end(args);
}

__attribute__((__weak__)) void error_at_line(int status, int code, const char *file, unsigned int line, const char *format, ...)
{
	static const char *last_file;
	static unsigned int last_line;
	if (error_one_per_line && file && last_file && last_line == line && !strcmp(last_file, file)) return;
	last_file = file, last_line = line;
	va_list args;
	va_start(args, format);
	report(status, code, file, line, format, args);
	va_end(args);
}

int backtrace(void **buffer, int size)
{
	return 0;
}

char **backtrace_symbols(void *const *buffer, int size)
{
	return malloc(sizeof(char *));
}

void backtrace_symbols_fd(void *const *buffer, int size, int fd)
{
}
