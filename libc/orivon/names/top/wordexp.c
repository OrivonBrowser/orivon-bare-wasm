// wordexp expands the words itself, as a POSIX shell does: tilde, variables, arithmetic, quotes, field splitting and
// file names. Only a command substitution needs a shell, which popen starts.
#include <wordexp.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <glob.h>
#include <fnmatch.h>
#include <pwd.h>
#include "wordexp_impl.h"

static void text_add(struct text *t, char c)
{
	if (t->failed) return;
	if (t->length + 2 > t->size) {
		size_t size = t->size ? t->size * 2 : 64;
		char *p = realloc(t->bytes, size);
		if (!p) {
			t->failed = 1;
			return;
		}
		t->bytes = p;
		t->size = size;
	}
	t->bytes[t->length++] = c;
	t->bytes[t->length] = 0;
}

static int push(struct run *r, char *word)
{
	if (!word) return WRDE_NOSPACE;
	wordexp_t *w = r->out;
	size_t offs = r->flags & WRDE_DOOFFS ? w->we_offs : 0;
	char **list = realloc(w->we_wordv, (offs + w->we_wordc + 2) * sizeof *list);
	if (!list) {
		free(word);
		return WRDE_NOSPACE;
	}
	if (!w->we_wordv)
		for (size_t i = 0; i < offs; i++) list[i] = 0;
	w->we_wordv = list;
	list[offs + w->we_wordc++] = word;
	list[offs + w->we_wordc] = 0;
	return 0;
}

// The field being made: its bytes, and beside them the pattern glob would read, in which quoted bytes are escaped.
static int end_field(struct run *r, int even_empty)
{
	struct field *f = &r->field;
	if (!f->present && !even_empty) return 0;
	int e = f->plain.failed || f->pattern.failed ? WRDE_NOSPACE : 0;
	if (!e && f->wild) {
		glob_t found;
		int g = glob(f->pattern.bytes, 0, 0, &found);
		if (g == GLOB_NOSPACE) e = WRDE_NOSPACE;
		else if (!g) {
			for (size_t i = 0; !e && i < found.gl_pathc; i++) e = push(r, strdup(found.gl_pathv[i]));
			globfree(&found);
		} else e = push(r, strdup(f->plain.bytes));
	} else if (!e) e = push(r, strdup(f->plain.bytes ? f->plain.bytes : ""));
	f->plain.length = f->pattern.length = 0;
	if (f->plain.bytes) f->plain.bytes[0] = 0;
	if (f->pattern.bytes) f->pattern.bytes[0] = 0;
	f->present = f->wild = 0;
	return e;
}

static void field_add(struct run *r, char c, int quoted)
{
	struct field *f = &r->field;
	f->present = 1;
	text_add(&f->plain, c);
	if (quoted && strchr("*?[]\\", c)) text_add(&f->pattern, '\\');
	else if (!quoted && strchr("*?[", c)) f->wild = 1;
	text_add(&f->pattern, c);
}

// One byte of the result of an expansion outside quotes, which IFS splits.
static int split_add(struct run *r, char c)
{
	const char *ifs = getenv("IFS");
	if (!ifs) ifs = " \t\n";
	if (!c || !strchr(ifs, c)) {
		// What an expansion says is not a pattern, as glibc has it.
		field_add(r, c, 1);
		r->after_space = 0;
		return 0;
	}
	if (strchr(" \t\n", c)) {
		if (!r->field.present) return 0;
		r->after_space = 1;
		return end_field(r, 0);
	}
	// Spaces before this delimiter ended the field already.
	int e = r->after_space && !r->field.present ? 0 : end_field(r, 1);
	r->after_space = 0;
	return e;
}

int __wordexp_emit(struct run *r, struct sink *to, char c, enum from from)
{
	if (to->text) {
		if (to->pattern && from == QUOTED && strchr("*?[]\\", c)) text_add(to->text, '\\');
		text_add(to->text, c);
		return to->text->failed ? WRDE_NOSPACE : 0;
	}
	if (from == EXPANDED) return split_add(r, c);
	r->after_space = 0;
	field_add(r, c, from == QUOTED);
	return 0;
}

static int emit_string(struct run *r, struct sink *to, const char *s, enum from from)
{
	int e = 0;
	while (!e && *s) e = __wordexp_emit(r, to, *s++, from);
	return e;
}

int __wordexp_value(struct run *r, struct sink *to, const char *value, int quoted)
{
	return emit_string(r, to, value, quoted ? QUOTED : EXPANDED);
}

// A tilde is expanded where a word begins, and after the = of an assignment.
static int tilde_here(const char *word, const char *s)
{
	if (s == word) return 1;
	if (s[-1] != '=') return 0;
	for (const char *p = word; p < s - 1; p++)
		if (!isalnum((unsigned char)*p) && *p != '_') return 0;
	return 1;
}

// ~ and ~name, up to the first slash.
static const char *tilde(struct run *r, struct sink *to, const char *s, const char *end, int *error)
{
	const char *p = s + 1;
	while (p < end && *p != '/' && !strchr(" \t\n\"'\\$`", *p)) p++;
	if (p < end && *p != '/' && *p != ' ' && *p != '\t') return 0;
	char name[256];
	size_t n = p - s - 1;
	if (n >= sizeof name) return 0;
	memcpy(name, s + 1, n);
	name[n] = 0;
	const char *home = n ? 0 : getenv("HOME");
	if (!home) {
		struct passwd *pw = n ? getpwnam(name) : getpwuid(getuid());
		if (pw) home = pw->pw_dir;
	}
	if (!home) return 0;
	*error = emit_string(r, to, home, QUOTED);
	return p;
}

// Expands s to end into the sink. `quoted` is inside double quotes; `from` is what a plain byte counts as.
int __wordexp_expand(struct run *r, struct sink *to, const char *s, const char *end, int quoted, enum from from)
{
	const char *word = s;
	int e = 0;
	while (!e && s < end) {
		char c = *s;
		if (c == '\\') {
			if (s + 1 >= end) return WRDE_SYNTAX;
			if (quoted && !strchr("$`\"\\\n", s[1])) e = __wordexp_emit(r, to, c, QUOTED), s++;
			else {
				if (s[1] != '\n') e = __wordexp_emit(r, to, s[1], QUOTED);
				s += 2;
			}
		} else if (c == '\'' && !quoted) {
			const char *close = memchr(s + 1, '\'', end - s - 1);
			if (!close) return WRDE_SYNTAX;
			if (!to->text) r->field.present = 1;
			for (s++; !e && s < close; s++) e = __wordexp_emit(r, to, *s, QUOTED);
			s++;
		} else if (c == '"') {
			const char *close = __wordexp_match(s, end, '"');
			if (!close) return WRDE_SYNTAX;
			// "$@" with no parameters is no field at all, and every other "" is an empty one.
			if (!to->text && !(close - s == 3 && !memcmp(s + 1, "$@", 2))) r->field.present = 1;
			e = __wordexp_expand(r, to, s + 1, close, 1, QUOTED);
			s = close + 1;
		} else if (c == '$') {
			s = __wordexp_dollar(r, to, s, end, quoted, &e);
		} else if (c == '`') {
			const char *close = __wordexp_match(s, end, '`');
			if (!close) return WRDE_SYNTAX;
			e = __wordexp_command(r, to, s + 1, close, quoted, 1);
			s = close + 1;
		} else {
			const char *after = c == '~' && !quoted && tilde_here(word, s) ? tilde(r, to, s, end, &e) : 0;
			if (after) s = after;
			else e = __wordexp_emit(r, to, c, quoted ? QUOTED : from), s++;
		}
	}
	return e;
}

void wordfree(wordexp_t *w)
{
	if (!w->we_wordv) return;
	for (size_t i = 0; i < w->we_wordc; i++) free(w->we_wordv[w->we_offs + i]);
	free(w->we_wordv);
	w->we_wordv = 0;
	w->we_wordc = 0;
}

int wordexp(const char *restrict words, wordexp_t *restrict w, int flags)
{
	if (flags & WRDE_REUSE) {
		if (!(flags & WRDE_DOOFFS)) w->we_offs = 0;
		wordfree(w);
	}
	if (!(flags & WRDE_APPEND)) {
		w->we_wordc = 0;
		w->we_wordv = 0;
		if (!(flags & WRDE_DOOFFS)) w->we_offs = 0;
	}
	struct run r = { .out = w, .flags = flags };
	struct sink to = { 0 };
	size_t before = w->we_wordc;
	const char *s = words, *end = s + strlen(s);
	int e = 0, saved = errno;
	// An empty list has its ending null all the same.
	if (!w->we_wordv) {
		size_t offs = flags & WRDE_DOOFFS ? w->we_offs : 0;
		w->we_wordv = calloc(offs + 1, sizeof *w->we_wordv);
		if (!w->we_wordv) return WRDE_NOSPACE;
	}
	while (!e && s < end) {
		if (*s == ' ' || *s == '\t') {
			e = end_field(&r, 0);
			s++;
		} else if (strchr("\n|&;<>(){}", *s)) {
			e = WRDE_BADCHAR;
		} else {
			// One word, to the next unquoted blank or character a shell keeps to itself.
			const char *p = __wordexp_word(s, end);
			if (!p) e = WRDE_SYNTAX;
			else e = __wordexp_expand(&r, &to, s, p, 0, LITERAL), s = p;
		}
	}
	if (!e) e = end_field(&r, 0);
	free(r.field.plain.bytes);
	free(r.field.pattern.bytes);
	errno = saved;
	if (e && e != WRDE_NOSPACE) {
		// Only the words of this call are given back.
		size_t offs = flags & WRDE_DOOFFS ? w->we_offs : 0;
		while (w->we_wordc > before) {
			free(w->we_wordv[offs + --w->we_wordc]);
			w->we_wordv[offs + w->we_wordc] = 0;
		}
		if (!(flags & WRDE_APPEND)) wordfree(w);
	}
	return e;
}
