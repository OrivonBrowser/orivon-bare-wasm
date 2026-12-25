// What a $ or a back quote begins, and where each of the pairs of a shell word ends.
#include <wordexp.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <fnmatch.h>
#include "wordexp_impl.h"

// The close that ends what s begins (s points at the opening byte), past quotes and what nests inside.
const char *__wordexp_match(const char *s, const char *end, char close)
{
	char open = *s;
	for (s++; s < end; s++) {
		if (*s == close) return s;
		if (*s == '\\') s++;
		else if (*s == '\'' && close != '"' && close != '`') {
			s = memchr(s + 1, '\'', end - s - 1);
			if (!s) return 0;
		} else if (*s == '"' && close != '"') {
			s = __wordexp_match(s, end, '"');
			if (!s) return 0;
		} else if (*s == '`' && close != '`') {
			s = __wordexp_match(s, end, '`');
			if (!s) return 0;
		} else if (*s == '$' && s + 1 < end && (s[1] == '(' || s[1] == '{')) {
			s = __wordexp_match(s + 1, end, s[1] == '(' ? ')' : '}');
			if (!s) return 0;
		} else if (*s == '(' && open == '(') {
			s = __wordexp_match(s, end, ')');
			if (!s) return 0;
		}
	}
	return 0;
}

const char *__wordexp_word(const char *s, const char *end)
{
	while (s < end && !strchr(" \t\n|&;<>(){}", *s)) {
		const char *close = s;
		if (*s == '\\') close = s + 1 < end ? s + 1 : 0;
		else if (*s == '\'') close = memchr(s + 1, '\'', end - s - 1);
		else if (*s == '"' || *s == '`') close = __wordexp_match(s, end, *s);
		else if (*s == '$' && s + 1 < end && (s[1] == '(' || s[1] == '{'))
			close = __wordexp_match(s + 1, end, s[1] == '(' ? ')' : '}');
		if (!close) return 0;
		s = close + 1;
	}
	return s;
}

int __wordexp_command(struct run *r, struct sink *to, const char *s, const char *end, int quoted, int backquoted)
{
	if (r->flags & WRDE_NOCMD) return WRDE_CMDSUB;
	// The command is popen's to run, with standard error thrown away unless it was asked for.
	size_t n = end - s, at = 0;
	static const char silent[] = "exec 2>/dev/null;";
	char *command = malloc(sizeof silent + n + 1);
	if (!command) return WRDE_NOSPACE;
	if (!(r->flags & WRDE_SHOWERR)) at = strlen(strcpy(command, silent));
	for (; s < end; s++) {
		if (backquoted && *s == '\\' && s + 1 < end && strchr("$`\\", s[1])) s++;
		command[at++] = *s;
	}
	command[at] = 0;
	FILE *f = popen(command, "r");
	free(command);
	// No shell to start: the substitution is one that is not allowed here.
	if (!f) return WRDE_CMDSUB;
	int c, e = 0;
	size_t newlines = 0;
	// The newlines at the end are not part of what the command said.
	while (!e && (c = getc(f)) != EOF) {
		if (c == '\n') {
			newlines++;
			continue;
		}
		for (; !e && newlines; newlines--) e = __wordexp_emit(r, to, '\n', quoted ? QUOTED : EXPANDED);
		if (!e && c) e = __wordexp_emit(r, to, c, quoted ? QUOTED : EXPANDED);
	}
	pclose(f);
	return e;
}

static int name_byte(char c)
{
	return isalnum((unsigned char)c) || c == '_';
}

// The value of a parameter, or null where it is not set. There are no positional parameters.
static const char *value_of(const char *name, char *spare)
{
	if (!strcmp(name, "$")) {
		sprintf(spare, "%d", (int)getpid());
		return spare;
	}
	if (!strcmp(name, "#") || !strcmp(name, "?")) return "0";
	if (!strcmp(name, "0")) return getenv("_") ? getenv("_") : "";
	if (strchr("@*-!", name[0]) || isdigit((unsigned char)name[0])) return 0;
	return getenv(name);
}

// The word of ${name-word} and the like, as a text of its own.
static int word_text(struct run *r, const char *s, const char *end, int quoted, int pattern, struct text *out)
{
	struct sink to = { .text = out, .pattern = pattern };
	int e = __wordexp_expand(r, &to, s, end, quoted, LITERAL);
	if (!e && !out->bytes) {
		out->bytes = strdup("");
		if (!out->bytes) e = WRDE_NOSPACE;
	}
	return e;
}

// ${name#pattern}, ##, % and %%: the value without the shortest or longest start or end that the pattern matches.
static int trim(struct run *r, struct sink *to, const char *value, char side, int longest, const char *pattern, int quoted)
{
	size_t n = strlen(value), from = 0, length = n;
	char *copy = strdup(value);
	if (!copy) return WRDE_NOSPACE;
	for (size_t i = 0; i <= n; i++) {
		size_t cut = longest ? n - i : i;
		int match;
		if (side == '#') {
			char keep = copy[cut];
			copy[cut] = 0;
			match = !fnmatch(pattern, copy, 0);
			copy[cut] = keep;
			if (match) from = cut, length = n - cut;
		} else {
			match = !fnmatch(pattern, copy + n - cut, 0);
			if (match) length = n - cut;
		}
		if (match) break;
	}
	copy[from + length] = 0;
	int e = __wordexp_value(r, to, copy + from, quoted);
	free(copy);
	return e;
}

static int braces(struct run *r, struct sink *to, const char *s, const char *end, int quoted)
{
	int length = s < end && *s == '#' && s + 1 < end;
	if (length) s++;
	const char *p = s;
	if (p < end && name_byte(*p)) while (p < end && name_byte(*p)) p++;
	else if (p < end && strchr("$#?@*-!", *p)) p++;
	if (p == s) return WRDE_SYNTAX;
	char *name = strndup(s, p - s), spare[32];
	if (!name) return WRDE_NOSPACE;
	const char *value = value_of(name, spare);
	int e = 0;
	if (length || p == end) {
		if (p != end) e = WRDE_SYNTAX;
		else if (!value && (r->flags & WRDE_UNDEF)) e = WRDE_BADVAL;
		else if (length) {
			snprintf(spare, sizeof spare, "%zu", value ? strlen(value) : 0);
			e = __wordexp_value(r, to, spare, quoted);
		} else if (value) e = __wordexp_value(r, to, value, quoted);
		free(name);
		return e;
	}
	int colon = *p == ':';
	if (colon) p++;
	char op = p < end ? *p++ : 0;
	int unset = !value || (colon && !*value);
	struct text word = { 0 };
	if (op == '#' || op == '%') {
		int longest = p < end && *p == op;
		if (longest) p++;
		if (colon) e = WRDE_SYNTAX;
		else if (!value && (r->flags & WRDE_UNDEF)) e = WRDE_BADVAL;
		else if (!(e = word_text(r, p, end, 0, 1, &word)))
			e = trim(r, to, value ? value : "", op, longest, word.bytes, quoted);
	} else if (op == '-' || op == '=' || op == '?' || op == '+') {
		int use_word = op == '+' ? !unset : unset;
		if (!use_word) {
			if (op != '+' && value) e = __wordexp_value(r, to, value, quoted);
		} else if (op == '-' || op == '+') {
			e = __wordexp_expand(r, to, p, end, quoted, quoted ? QUOTED : EXPANDED);
		} else if (!(e = word_text(r, p, end, quoted, 0, &word))) {
			if (op == '=') {
				setenv(name, word.bytes, 1);
				e = __wordexp_value(r, to, word.bytes, quoted);
			} else {
				// glibc says so where errors are shown, and expands to nothing.
				if (r->flags & WRDE_SHOWERR)
					fprintf(stderr, "%s: %s\n", name, word.length ? word.bytes : "parameter null or not set");
			}
		}
	} else e = WRDE_SYNTAX;
	free(word.bytes);
	free(name);
	return e;
}

const char *__wordexp_dollar(struct run *r, struct sink *to, const char *s, const char *end, int quoted, int *error)
{
	const char *p = s + 1;
	if (p < end && *p == '(') {
		const char *close = __wordexp_match(p, end, ')');
		if (!close) return *error = WRDE_SYNTAX, end;
		if (p[1] == '(' && close[-1] == ')' && close - p > 2) {
			// $((...)) is a sum, not a command.
			struct text inside = { 0 };
			long long value;
			*error = word_text(r, p + 2, close - 1, 1, 0, &inside);
			if (!*error) *error = __wordexp_sum(inside.bytes, &value, r->flags);
			if (!*error) {
				char out[32];
				snprintf(out, sizeof out, "%lld", value);
				*error = __wordexp_value(r, to, out, quoted);
			}
			free(inside.bytes);
		} else *error = __wordexp_command(r, to, p + 1, close, quoted, 0);
		return close + 1;
	}
	if (p < end && *p == '{') {
		const char *close = __wordexp_match(p, end, '}');
		if (!close) return *error = WRDE_SYNTAX, end;
		*error = braces(r, to, p + 1, close, quoted);
		return close + 1;
	}
	const char *q = p;
	if (q < end && (isalpha((unsigned char)*q) || *q == '_')) while (q < end && name_byte(*q)) q++;
	else if (q < end && (isdigit((unsigned char)*q) || strchr("$#?@*-!", *q))) q++;
	if (q == p) {
		*error = __wordexp_emit(r, to, '$', quoted ? QUOTED : LITERAL);
		return p;
	}
	char *name = strndup(p, q - p), spare[32];
	if (!name) return *error = WRDE_NOSPACE, end;
	const char *value = value_of(name, spare);
	if (value) *error = __wordexp_value(r, to, value, quoted);
	else if (r->flags & WRDE_UNDEF) *error = WRDE_BADVAL;
	free(name);
	return q;
}
