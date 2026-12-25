// The texts of --help and --usage: the usage line, the doc, each option in a column beside what it does.
#include <argp.h>
#include <stdlib.h>
#include <string.h>
#include "argp_impl.h"

#define DOC_COLUMN 29
#define WIDTH 79

// Text broken at blanks, each line indented; `column` is where the first one starts.
static void wrapped(FILE *f, const char *text, size_t length, int column, int indent)
{
	const char *end = text + length;
	while (text < end) {
		const char *space = 0, *p = text;
		int at = column;
		for (; p < end && *p != '\n' && (at < WIDTH || !space); p++, at++)
			if (*p == ' ') space = p;
		if (p < end && *p != '\n' && space) p = space;
		fwrite(text, 1, p - text, f);
		putc('\n', f);
		text = p < end ? p + 1 : p;
		if (text < end) {
			fprintf(f, "%*s", indent, "");
			column = indent;
		}
	}
}

static int ends(const struct argp_option *o)
{
	return !o->name && !o->key && !o->doc && !o->group;
}

static void options_of(FILE *f, const struct argp *a)
{
	const struct argp_option *o = a->options;
	while (o && !ends(o)) {
		if (!o->name && !o->key) {
			fprintf(f, "\n %s\n", o->doc ? o->doc : "");
			o++;
			continue;
		}
		const struct argp_option *first = o, *after = o + 1;
		while (!ends(after) && (after->flags & OPTION_ALIAS)) after++;
		if (first->flags & OPTION_HIDDEN) {
			o = after;
			continue;
		}
		int column = 0, any_short = 0, any = 0;
		if (first->flags & OPTION_DOC) column += fprintf(f, "  %s", first->name ? first->name : "");
		else {
			for (const struct argp_option *p = first; p < after; p++)
				if (__argp_is_short(p) && !(p->flags & OPTION_HIDDEN)) {
					column += fprintf(f, "%s-%c", any ? ", " : "  ", p->key);
					any = any_short = 1;
				}
			if (!any) column += fprintf(f, "      ");
			int longs = 0;
			for (const struct argp_option *p = first; p < after; p++)
				if (p->name && !(p->flags & OPTION_HIDDEN)) {
					column += fprintf(f, "%s--%s", any_short || longs ? ", " : "", p->name);
					if (first->arg)
						column += fprintf(f, first->flags & OPTION_ARG_OPTIONAL ? "[=%s]" : "=%s", first->arg);
					longs = 1;
				}
			if (!longs && first->arg && any_short)
				column += fprintf(f, first->flags & OPTION_ARG_OPTIONAL ? "[%s]" : " %s", first->arg);
		}
		if (first->doc) {
			if (column >= DOC_COLUMN) fprintf(f, "\n%*s", DOC_COLUMN, ""), column = DOC_COLUMN;
			else column += fprintf(f, "%*s", DOC_COLUMN - column, "");
			wrapped(f, first->doc, strlen(first->doc), column, DOC_COLUMN);
		} else putc('\n', f);
		o = after;
	}
	for (const struct argp_child *c = a->children; c && c->argp; c++) {
		if (c->header && *c->header) fprintf(f, "\n %s\n", c->header);
		options_of(f, c->argp);
	}
}

// The part of the doc before the options or after them: a vertical tab divides the two.
static void doc_of(FILE *f, const struct argp *a, int after)
{
	if (a->doc) {
		const char *split = strchr(a->doc, '\v');
		const char *text = after ? (split ? split + 1 : 0) : a->doc;
		if (text && *text && *text != '\v') {
			if (after) putc('\n', f);
			wrapped(f, text, !after && split ? (size_t)(split - text) : strlen(text), 0, 0);
		}
	}
	for (const struct argp_child *c = a->children; c && c->argp; c++) doc_of(f, c->argp, after);
}

void __argp_print_help(const struct argp *a, const struct argp_state *state, FILE *f, unsigned flags, const char *name)
{
	if (flags & (ARGP_HELP_USAGE | ARGP_HELP_SHORT_USAGE)) {
		// An args_doc with line breaks is one way of calling the program a line.
		const char *args = a && a->args_doc ? a->args_doc : "";
		for (int first = 1;; first = 0) {
			size_t length = strcspn(args, "\n");
			fprintf(f, "%s %s [OPTION...]%s%.*s\n", first ? "Usage:" : "  or: ", name, length ? " " : "", (int)length, args);
			if (!args[length]) break;
			args += length + 1;
		}
	}
	if ((flags & ARGP_HELP_PRE_DOC) && a) doc_of(f, a, 0);
	if (flags & ARGP_HELP_SEE) fprintf(f, "Try `%s --help' or `%s --usage' for more information.\n", name, name);
	if (flags & ARGP_HELP_LONG) {
		if (a) {
			putc('\n', f);
			options_of(f, a);
		}
		if (!state || !(state->flags & ARGP_NO_HELP)) {
			fputs("  -?, --help                 Give this help list\n", f);
			fputs("      --usage                Give a short usage message\n", f);
			if (argp_program_version || argp_program_version_hook) fputs("  -V, --version              Print program version\n", f);
		}
	}
	if ((flags & ARGP_HELP_POST_DOC) && a) doc_of(f, a, 1);
	if ((flags & ARGP_HELP_BUG_ADDR) && argp_program_bug_address)
		fprintf(f, "\nReport bugs to %s.\n", argp_program_bug_address);
}
