// argp_parse: every parser of the tree (a parser and its children) gets the keys GNU's gives it, and getopt_long reads
// the words.
#include <argp.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "argp_impl.h"

__attribute__((__weak__)) const char *argp_program_version;
__attribute__((__weak__)) void (*argp_program_version_hook)(FILE *, struct argp_state *);
__attribute__((__weak__)) const char *argp_program_bug_address;
__attribute__((__weak__)) error_t argp_err_exit_status = 64;

static size_t count_parsers(const struct argp *a)
{
	size_t n = 1;
	for (const struct argp_child *c = a->children; c && c->argp; c++) n += count_parsers(c->argp);
	return n;
}

static void add_parsers(struct parse *p, const struct argp *a, int parent, int index)
{
	int self = p->count++;
	p->parsers[self] = (struct parser){ .argp = a, .parent = parent, .index = index };
	int i = 0;
	for (const struct argp_child *c = a->children; c && c->argp; c++, i++) add_parsers(p, c->argp, self, i);
}

static int call(struct parse *p, int which, int key, char *arg)
{
	struct parser *one = &p->parsers[which];
	if (!one->argp->parser) return ARGP_ERR_UNKNOWN;
	p->state.input = one->input;
	p->state.child_inputs = one->child_inputs;
	p->state.hook = one->hook;
	int e = one->argp->parser(key, arg, &p->state);
	one->hook = p->state.hook;
	return e;
}

// A key every parser is told of; one that does not know it is no error.
static int tell(struct parse *p, int key)
{
	for (int i = 0; i < p->count; i++) {
		int e = call(p, i, key, 0);
		if (e && e != ARGP_ERR_UNKNOWN) return e;
	}
	return 0;
}

// An argument goes to the first parser that takes it, alone or as the rest of them.
static int argument(struct parse *p, char *arg)
{
	struct argp_state *s = &p->state;
	for (int i = 0; i < p->count; i++) {
		int before = s->next;
		int e = call(p, i, ARGP_KEY_ARG, arg);
		if (e == ARGP_ERR_UNKNOWN) {
			s->next = before - 1;
			e = call(p, i, ARGP_KEY_ARGS, 0);
			if (e == ARGP_ERR_UNKNOWN) {
				s->next = before;
				continue;
			}
			if (!e) {
				p->taken_rest = 1;
				if (s->next < before) s->next = s->argc;
			}
		}
		if (!e) {
			s->arg_num++;
		}
		return e;
	}
	return ARGP_ERR_UNKNOWN;
}

static int option(struct parse *p, int code, char *arg)
{
	// The parser's number, and the key the program gave, sign and all.
	int which = code >> 24, key = (int)((unsigned)code << 8) >> 8;
	return call(p, which - 1, key, arg);
}

error_t argp_parse(const struct argp *argp, int argc, char **argv, unsigned flags, int *index, void *input)
{
	struct parse p = { 0 };
	struct argp_state *s = &p.state;
	size_t parsers = argp ? count_parsers(argp) : 0;
	p.parsers = calloc(parsers + 1, sizeof *p.parsers);
	if (!p.parsers) return ENOMEM;
	if (argp) add_parsers(&p, argp, -1, 0);
	s->root_argp = argp;
	s->argc = argc;
	s->argv = argv;
	s->flags = flags;
	s->err_stream = stderr;
	s->out_stream = stdout;
	s->pstate = &p;
	char *slash = argc && argv[0] ? strrchr(argv[0], '/') : 0;
	s->name = argc && argv[0] ? (slash ? slash + 1 : argv[0]) : "";

	// The parsers are told in the order of the tree, each given its input before its children get theirs.
	int e = 0;
	if (p.count) p.parsers[0].input = input;
	for (int i = 0; !e && i < p.count; i++) {
		struct parser *one = &p.parsers[i];
		size_t children = 0;
		while (one->argp->children && one->argp->children[children].argp) children++;
		if (children) one->child_inputs = calloc(children, sizeof(void *));
		if (children && !one->child_inputs) e = ENOMEM;
		if (!e) {
			e = call(&p, i, ARGP_KEY_INIT, 0);
			if (e == ARGP_ERR_UNKNOWN) e = 0;
		}
		for (int j = i + 1; j < p.count; j++)
			if (p.parsers[j].parent == i)
				p.parsers[j].input = one->child_inputs ? one->child_inputs[p.parsers[j].index] : 0;
		// A parser with no function passes its input to its first child.
		if (!one->argp->parser && i + 1 < p.count && p.parsers[i + 1].parent == i) p.parsers[i + 1].input = one->input;
	}
	if (!e) e = __argp_words(&p, argument, option);
	if (!e && s->next >= argc) {
		if (!s->arg_num && !p.taken_rest) {
			for (int i = 0; !e && i < p.count; i++) {
				e = call(&p, i, ARGP_KEY_NO_ARGS, 0);
				if (e == ARGP_ERR_UNKNOWN) e = 0;
			}
		}
		if (!e) e = tell(&p, ARGP_KEY_END);
		if (!e) e = tell(&p, ARGP_KEY_SUCCESS);
		if (index) *index = s->next;
	} else if (!e) {
		if (index) *index = s->next;
		else {
			if (!(flags & ARGP_NO_ERRS)) fprintf(stderr, "%s: Too many arguments\n", s->name);
			argp_state_help(s, s->err_stream, ARGP_HELP_STD_ERR);
			e = EINVAL;
		}
	}
	if (e) {
		if (e == ARGP_ERR_UNKNOWN) e = EINVAL;
		tell(&p, ARGP_KEY_ERROR);
	}
	tell(&p, ARGP_KEY_FINI);
	for (int i = 0; i < p.count; i++) free(p.parsers[i].child_inputs);
	free(p.parsers);
	return e;
}

void argp_state_help(const struct argp_state *state, FILE *stream, unsigned flags)
{
	if (state && (state->flags & ARGP_NO_ERRS) && stream == state->err_stream) return;
	if (!stream) return;
	__argp_print_help(state ? state->root_argp : 0, state, stream, flags, state ? state->name : "");
	if (state && (state->flags & ARGP_NO_EXIT)) return;
	if (flags & ARGP_HELP_EXIT_ERR) exit(argp_err_exit_status);
	if (flags & ARGP_HELP_EXIT_OK) exit(0);
}

void argp_help(const struct argp *argp, FILE *stream, unsigned flags, char *name)
{
	__argp_print_help(argp, 0, stream, flags, name);
}

void argp_usage(const struct argp_state *state)
{
	argp_state_help(state, state ? state->err_stream : stderr, ARGP_HELP_STD_USAGE);
}

void argp_error(const struct argp_state *state, const char *format, ...)
{
	if (state && (state->flags & ARGP_NO_ERRS)) return;
	FILE *f = state ? state->err_stream : stderr;
	va_list args;
	va_start(args, format);
	fprintf(f, "%s: ", state ? state->name : "");
	vfprintf(f, format, args);
	putc('\n', f);
	va_end(args);
	argp_state_help(state, f, ARGP_HELP_STD_ERR);
}

void argp_failure(const struct argp_state *state, int status, int code, const char *format, ...)
{
	if (state && (state->flags & ARGP_NO_ERRS)) return;
	FILE *f = state ? state->err_stream : stderr;
	fputs(state ? state->name : "", f);
	if (format) {
		va_list args;
		va_start(args, format);
		fputs(": ", f);
		vfprintf(f, format, args);
		va_end(args);
	}
	if (code) fprintf(f, ": %s", strerror(code));
	putc('\n', f);
	if (status && !(state && (state->flags & ARGP_NO_EXIT))) exit(status);
}
