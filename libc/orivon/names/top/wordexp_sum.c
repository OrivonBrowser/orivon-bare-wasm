// The sums of $((...)): C's operators on long integers, with names standing for their values.
#include <wordexp.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "wordexp_impl.h"

struct sum {
	const char *at;
	int flags, error;
};

static const struct operator {
	const char *text;
	int level;
} operators[] = {
	{ "||", 1 }, { "&&", 2 }, { "==", 6 }, { "!=", 6 }, { "<=", 7 }, { ">=", 7 }, { "<<", 8 }, { ">>", 8 },
	{ "|", 3 }, { "^", 4 }, { "&", 5 }, { "<", 7 }, { ">", 7 }, { "+", 9 }, { "-", 9 }, { "*", 10 }, { "/", 10 }, { "%", 10 },
};

static void spaces(struct sum *s)
{
	while (isspace((unsigned char)*s->at)) s->at++;
}

static long long conditional(struct sum *s);

static long long operand(struct sum *s)
{
	spaces(s);
	char c = *s->at;
	if (c == '-' || c == '+' || c == '!' || c == '~') {
		s->at++;
		unsigned long long v = operand(s);
		return c == '-' ? 0 - v : c == '!' ? !v : c == '~' ? ~v : v;
	}
	if (c == '(') {
		s->at++;
		long long v = conditional(s);
		spaces(s);
		if (*s->at != ')') s->error = WRDE_SYNTAX;
		else s->at++;
		return v;
	}
	if (isdigit((unsigned char)c)) {
		char *end;
		long long v = strtoll(s->at, &end, 0);
		s->at = end;
		return v;
	}
	if (isalpha((unsigned char)c) || c == '_') {
		const char *start = s->at;
		while (isalnum((unsigned char)*s->at) || *s->at == '_') s->at++;
		char name[128];
		size_t n = s->at - start;
		if (n >= sizeof name) n = sizeof name - 1;
		memcpy(name, start, n);
		name[n] = 0;
		const char *value = getenv(name);
		if (!value && (s->flags & WRDE_UNDEF)) s->error = WRDE_BADVAL;
		return value ? strtoll(value, 0, 0) : 0;
	}
	s->error = WRDE_SYNTAX;
	return 0;
}

static long long binary(struct sum *s, int lowest)
{
	long long left = operand(s);
	while (!s->error) {
		spaces(s);
		const struct operator *found = 0;
		for (size_t i = 0; !found && i < sizeof operators / sizeof *operators; i++)
			if (!strncmp(s->at, operators[i].text, strlen(operators[i].text))) found = &operators[i];
		if (!found || found->level < lowest) break;
		s->at += strlen(found->text);
		long long right = binary(s, found->level + 1);
		unsigned long long a = left, b = right;
		const char *op = found->text;
		if (!strcmp(op, "||")) left = left || right;
		else if (!strcmp(op, "&&")) left = left && right;
		else if (!strcmp(op, "==")) left = left == right;
		else if (!strcmp(op, "!=")) left = left != right;
		else if (!strcmp(op, "<=")) left = left <= right;
		else if (!strcmp(op, ">=")) left = left >= right;
		else if (!strcmp(op, "<<")) left = a << (b & 63);
		else if (!strcmp(op, ">>")) left = left >> (b & 63);
		else if (*op == '|') left = a | b;
		else if (*op == '^') left = a ^ b;
		else if (*op == '&') left = a & b;
		else if (*op == '<') left = left < right;
		else if (*op == '>') left = left > right;
		else if (*op == '+') left = a + b;
		else if (*op == '-') left = a - b;
		else if (*op == '*') left = a * b;
		else if (!right) s->error = WRDE_SYNTAX;
		else if (right == -1) left = *op == '/' ? (long long)(0 - a) : 0;
		else left = *op == '/' ? left / right : left % right;
	}
	return left;
}

static long long conditional(struct sum *s)
{
	long long v = binary(s, 1);
	spaces(s);
	if (*s->at != '?') return v;
	s->at++;
	long long yes = conditional(s);
	spaces(s);
	if (*s->at != ':') {
		s->error = WRDE_SYNTAX;
		return 0;
	}
	s->at++;
	long long no = conditional(s);
	return v ? yes : no;
}

int __wordexp_sum(const char *text, long long *out, int flags)
{
	struct sum s = { .at = text, .flags = flags };
	spaces(&s);
	*out = *s.at ? conditional(&s) : 0;
	spaces(&s);
	if (!s.error && *s.at) s.error = WRDE_SYNTAX;
	return s.error;
}
