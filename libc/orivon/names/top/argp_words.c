// The words of the command line, read by getopt_long over the options of every parser.
#include <argp.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "argp_impl.h"

#define CODE(parser, key) ((parser) << 24 | ((key) & 0xffffff))
#define HELP 0x7f000001
#define USAGE 0x7f000002
#define VERSION 0x7f000003

int __argp_is_short(const struct argp_option *o)
{
	return o->key > 0 && o->key < 256 && isprint(o->key) && !(o->flags & OPTION_DOC);
}

static int ends(const struct argp_option *o)
{
	return !o->name && !o->key && !o->doc && !o->group;
}

struct tables {
	struct option *longs;
	char *shorts;
	int *codes;
	size_t count, shorts_length;
};

static int fill(struct parse *p, struct tables *t)
{
	size_t options = 4;
	for (int i = 0; i < p->count; i++)
		for (const struct argp_option *o = p->parsers[i].argp->options; o && !ends(o); o++) options++;
	t->longs = calloc(options + 1, sizeof *t->longs);
	t->shorts = calloc(options * 3 + 8, 1);
	t->codes = calloc(256, sizeof *t->codes);
	if (!t->longs || !t->shorts || !t->codes) return ENOMEM;
	char *s = t->shorts;
	if (p->state.flags & ARGP_IN_ORDER) *s++ = '-';
	else if (p->state.flags & ARGP_NO_ARGS) *s++ = '+';
	*s++ = ':';
	for (int i = 0; i < p->count; i++) {
		const struct argp_option *real = 0;
		for (const struct argp_option *o = p->parsers[i].argp->options; o && !ends(o); o++) {
			if (!(o->flags & OPTION_ALIAS)) real = o;
			const struct argp_option *takes = o->flags & OPTION_ALIAS && real ? real : o;
			if ((takes->flags & OPTION_DOC) || (o->flags & OPTION_DOC)) continue;
			int key = o->key ? o->key : takes->key;
			int has = !takes->arg ? no_argument : takes->flags & OPTION_ARG_OPTIONAL ? optional_argument : required_argument;
			if (o->name) t->longs[t->count++] = (struct option){ o->name, has, 0, CODE(i + 1, key) };
			if (__argp_is_short(o) && !t->codes[o->key]) {
				t->codes[o->key] = CODE(i + 1, key);
				*s++ = o->key;
				if (has) *s++ = ':';
				if (has == optional_argument) *s++ = ':';
			}
		}
	}
	if (!(p->state.flags & ARGP_NO_HELP)) {
		t->longs[t->count++] = (struct option){ "help", no_argument, 0, HELP };
		t->longs[t->count++] = (struct option){ "usage", no_argument, 0, USAGE };
		if (!t->codes['?']) t->codes['?'] = HELP, *s++ = '?';
		if (argp_program_version || argp_program_version_hook) {
			t->longs[t->count++] = (struct option){ "version", no_argument, 0, VERSION };
			if (!t->codes['V']) t->codes['V'] = VERSION, *s++ = 'V';
		}
	}
	return 0;
}

static int standard(struct parse *p, int code)
{
	struct argp_state *s = &p->state;
	if (code == HELP) argp_state_help(s, s->out_stream, ARGP_HELP_STD_HELP);
	else if (code == USAGE) argp_state_help(s, s->out_stream, ARGP_HELP_USAGE | ARGP_HELP_EXIT_OK);
	else {
		if (argp_program_version_hook) argp_program_version_hook(s->out_stream, s);
		else fprintf(s->out_stream, "%s\n", argp_program_version);
		if (!(s->flags & ARGP_NO_EXIT)) exit(0);
	}
	return 0;
}

int __argp_words(struct parse *p, int (*argument)(struct parse *, char *), int (*option)(struct parse *, int, char *))
{
	struct argp_state *s = &p->state;
	struct tables t = { 0 };
	int e = fill(p, &t);
	int argc = s->argc;
	char **argv = s->argv;
	// With no program name in front, one is put there for getopt to skip.
	int shift = s->flags & ARGP_PARSE_ARGV0 ? 1 : 0;
	if (shift && !e) {
		argv = calloc(argc + 2, sizeof *argv);
		if (argv) {
			argv[0] = "";
			memcpy(argv + 1, s->argv, argc * sizeof *argv);
			argc++;
		} else e = ENOMEM;
	}
	int saved_opterr = opterr;
	opterr = 0;
	optind = 0;
	int first = 1;
	while (!e) {
		int at = first ? 1 : optind;
		int code = s->flags & ARGP_LONG_ONLY ? getopt_long_only(argc, argv, t.shorts, t.longs, 0)
			: getopt_long(argc, argv, t.shorts, t.longs, 0);
		first = 0;
		if (code == -1) break;
		s->next = optind - shift;
		if (code == 1 && (s->flags & ARGP_IN_ORDER)) {
			e = argument(p, optarg);
			optind = s->next + shift;
			continue;
		}
		if (code == '?' || code == ':') {
			// A '?' the program may type itself is its help; optopt then says nothing.
			if (code == '?' && optopt == 0 && at < argc && !strcmp(argv[at], "-?") && t.codes['?'] == HELP) code = '?';
			else {
				if (!(s->flags & ARGP_NO_ERRS)) {
					if (code == ':') fprintf(stderr, "%s: option '%s' requires an argument\n", s->name, argv[at]);
					else fprintf(stderr, "%s: unrecognized option '%s'\n", s->name, argv[at]);
				}
				argp_state_help(s, s->err_stream, ARGP_HELP_STD_ERR);
				e = EINVAL;
				break;
			}
		}
		if (code > 0 && code < 256) code = t.codes[code];
		if (code >= HELP) e = standard(p, code);
		else {
			e = option(p, code, optarg);
			if (e == ARGP_ERR_UNKNOWN) e = EINVAL;
		}
		optind = s->next + shift;
	}
	if (!e) {
		s->next = optind - shift;
		s->quoted = 0;
		if (optind > 1 && !strcmp(argv[optind - 1], "--")) s->quoted = optind - shift;
		while (!e && s->next < s->argc && !(s->flags & ARGP_NO_ARGS)) {
			char *arg = s->argv[s->next++];
			int before = s->next;
			e = argument(p, arg);
			if (e == ARGP_ERR_UNKNOWN) {
				// Nobody takes it: the rest is the caller's.
				s->next = before - 1;
				e = 0;
				break;
			}
		}
	}
	opterr = saved_opterr;
	if (shift && argv != s->argv) free(argv);
	free(t.longs), free(t.shorts), free(t.codes);
	return e;
}
