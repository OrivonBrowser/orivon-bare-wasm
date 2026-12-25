// argp, obstack, error and fts, as GNU programs use them.
// build: fork
#include <argp.h>
#include <obstack.h>
#include <error.h>
#include <fts.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

#define obstack_chunk_alloc malloc
#define obstack_chunk_free free

struct arguments { int verbose, level; const char *output, *files[4]; int count; };

static const struct argp_option options[] = {
	{ "verbose", 'v', 0, 0, "Say more" },
	{ "chatty", 0, 0, OPTION_ALIAS },
	{ "output", 'o', "FILE", 0, "Write to FILE" },
	{ "level", 300, "N", OPTION_ARG_OPTIONAL, "Level" },
	{ 0 }
};

static error_t parse(int key, char *arg, struct argp_state *state)
{
	struct arguments *a = state->input;
	switch (key) {
	case 'v': a->verbose++; break;
	case 'o': a->output = arg; break;
	case 300: a->level = arg ? atoi(arg) : 9; break;
	case ARGP_KEY_ARG:
		if (state->arg_num >= 3) argp_usage(state);
		a->files[a->count++] = arg;
		break;
	case ARGP_KEY_END:
		if (!a->count) return EINVAL;
		break;
	case ARGP_KEY_SUCCESS: puts("success"); break;
	default: return ARGP_ERR_UNKNOWN;
	}
	return 0;
}

static const struct argp argp = { options, parse, "FILE...", "Does a thing." };

static void run(int argc, char **argv, unsigned flags)
{
	struct arguments a = { 0 };
	int e = argp_parse(&argp, argc, argv, flags, 0, &a);
	printf("parse %d: v%d level %d out %s", !!e, a.verbose, a.level, a.output ? a.output : "-");
	for (int i = 0; i < a.count; i++) printf(" %s", a.files[i]);
	putchar('\n');
}

static int by_name(const FTSENT **a, const FTSENT **b)
{
	return strcmp((*a)->fts_name, (*b)->fts_name);
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	char *one[] = { "p", "-vv", "one", "--output=x", "--level", "two", "--chatty", 0 };
	run(7, one, 0);
	char *two[] = { "p", "-ofile", "--level=3", "--", "-v", 0 };
	run(5, two, 0);
	char *three[] = { "p", "--nope", "f", 0 };
	run(3, three, ARGP_NO_EXIT | ARGP_NO_ERRS);
	char *four[] = { "p", "-v", 0 };
	run(2, four, ARGP_NO_EXIT | ARGP_NO_ERRS);

	struct obstack o;
	obstack_init(&o);
	for (int i = 0; i < 10000; i++) obstack_1grow(&o, 'a' + i % 26);
	obstack_1grow(&o, 0);
	char *big = obstack_finish(&o);
	char *small = obstack_copy0(&o, "hello", 5);
	obstack_printf(&o, "%d-%s", 7, "x");
	obstack_1grow(&o, 0);
	char *text = obstack_finish(&o);
	printf("obstack %zu %.5s %s %s\n", strlen(big), big + 26, small, text);
	obstack_free(&o, small);
	printf("after free %zu, base is %d\n", strlen(big), obstack_base(&o) == (void *)small);
	obstack_free(&o, 0);

	error_message_count = 0;
	error(0, 0, "not fatal %d", 1);
	error(0, 2, "with a code");
	printf("errors %u\n", error_message_count);

	mkdir("t", 0700), mkdir("t/b", 0700), mkdir("t/a", 0700);
	close(open("t/a/f", O_CREAT | O_WRONLY, 0600));
	close(open("t/z", O_CREAT | O_WRONLY, 0600));
	char *roots[] = { "t", 0 };
	for (int pass = 0; pass < 2; pass++) {
		FTS *f = fts_open(roots, FTS_PHYSICAL, by_name);
		FTSENT *e;
		while ((e = fts_read(f))) {
			printf("%d %d %s %s\n", e->fts_level, e->fts_info, e->fts_path, e->fts_name);
			if (pass && e->fts_info == FTS_D && !strcmp(e->fts_name, "a")) fts_set(f, e, FTS_SKIP);
		}
		fts_close(f);
	}
	FTS *f = fts_open(roots, FTS_PHYSICAL, by_name);
	fts_read(f);
	for (FTSENT *c = fts_children(f, 0); c; c = c->fts_link) printf("child %s ", c->fts_name);
	fts_read(f);
	printf("\nclosed %d\n", fts_close(f));
	char *none[] = { "missing", 0 };
	f = fts_open(none, FTS_LOGICAL, 0);
	FTSENT *e = fts_read(f);
	printf("missing %d\n", e->fts_info);
	fts_close(f);
	return 0;
}
