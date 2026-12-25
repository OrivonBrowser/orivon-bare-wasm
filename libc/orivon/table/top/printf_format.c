// parse_printf_format: the type of each argument a printf format takes, in the order the arguments are passed.
#include <ctype.h>
#include <printf.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <stdlib.h>

struct found { size_t count; size_t room; int *types; };

static void put(struct found *f, size_t at, int type)
{
	if (at < f->room) f->types[at] = type;
	if (at + 1 > f->count) f->count = at + 1;
}

// `123$` moves past it and answers 123; otherwise the text stays and it answers 0.
static size_t position(const char **text)
{
	const char *p = *text;
	size_t n = 0;
	while (isdigit((unsigned char)*p)) n = n * 10 + (*p++ - '0');
	if (*p != '$' || !n) return 0;
	*text = p + 1;
	return n;
}

// A width or precision: digits, or `*` which takes an int.
static void number(const char **text, struct found *f, size_t *next)
{
	if (**text == '*') {
		++*text;
		size_t at = position(text);
		put(f, at ? at - 1 : (*next)++, PA_INT);
	} else while (isdigit((unsigned char)**text)) ++*text;
}

size_t parse_printf_format(const char *format, size_t room, int *types)
{
	struct found f = { 0, room, types };
	size_t next = 0;
	while ((format = strchr(format, '%'))) {
		format++;
		if (*format == '%') { format++; continue; }
		size_t at = position(&format);
		while (*format && strchr("-+ #0'I", *format)) format++;
		number(&format, &f, &next);
		if (*format == '.') { format++; number(&format, &f, &next); }
		int size = 0;
		for (; *format && strchr("hlLqjzt", *format); format++) {
			if (*format == 'h') size = size == PA_FLAG_SHORT ? -1 : PA_FLAG_SHORT;
			else if (*format == 'l') size = size == PA_FLAG_LONG ? PA_FLAG_LONG_LONG : PA_FLAG_LONG;
			else if (*format == 'L' || *format == 'q') size = PA_FLAG_LONG_LONG;
			else if (*format == 'j') size = sizeof(intmax_t) > sizeof(long) ? PA_FLAG_LONG_LONG : PA_FLAG_LONG;
			else size = sizeof(size_t) > sizeof(int) ? PA_FLAG_LONG : 0;
		}
		int type;
		char c = *format;
		if (!c) break;
		format++;
		if (strchr("diouxXbB", c)) type = size == -1 ? PA_CHAR : PA_INT | size;
		else if (strchr("eEfFgGaA", c)) type = PA_DOUBLE | (size == PA_FLAG_LONG_LONG ? size : 0);
		else if (c == 'c') type = PA_CHAR; // glibc says the same of %lc and %ls.
		else if (c == 'C') type = PA_WCHAR;
		else if (c == 's') type = PA_STRING;
		else if (c == 'S') type = PA_WSTRING;
		else if (c == 'p') type = PA_POINTER;
		else if (c == 'n') type = PA_INT | PA_FLAG_PTR;
		else continue;
		put(&f, at ? at - 1 : next++, type);
	}
	return f.count;
}
