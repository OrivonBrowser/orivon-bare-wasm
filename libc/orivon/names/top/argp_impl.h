#include <argp.h>

struct parser {
	const struct argp *argp;
	int parent, index;
	void *input, *hook;
	void **child_inputs;
};

struct parse {
	struct argp_state state;
	struct parser *parsers;
	int count, taken_rest;
};

hidden int __argp_words(struct parse *, int (*argument)(struct parse *, char *), int (*option)(struct parse *, int, char *));
hidden void __argp_print_help(const struct argp *, const struct argp_state *, FILE *, unsigned, const char *);
hidden int __argp_is_short(const struct argp_option *);
