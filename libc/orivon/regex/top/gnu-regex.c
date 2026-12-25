// glibc's own regular expression functions: a pattern in any of its syntaxes is rewritten as an extended one, which
// regcomp compiles, and regexec does the matching.

#define _GNU_SOURCE
#include <ctype.h>
#include <stdio.h>
#include <regex.h>
#include <stdlib.h>
#include <string.h>

reg_syntax_t re_syntax_options;

reg_syntax_t re_set_syntax(reg_syntax_t syntax) {
	reg_syntax_t before = re_syntax_options;
	re_syntax_options = syntax;
	return before;
}

enum token { LITERAL, ANY, BRACKET, ALT, OPEN, CLOSE, STAR, PLUS, QUESTION, INTERVAL, BOL, EOL, BACKREF, CLASS, END };

struct out {
	char *text;
	size_t length, room;
	int failed;
};

static void put(struct out *out, const char *text, size_t length) {
	if (out->failed) return;
	if (out->length + length + 1 > out->room) {
		size_t room = (out->length + length) * 2 + 32;
		char *grown = realloc(out->text, room);
		if (!grown) {
			out->failed = 1;
			return;
		}
		out->text = grown;
		out->room = room;
	}
	memcpy(out->text + out->length, text, length);
	out->length += length;
	out->text[out->length] = 0;
}

static void puts_(struct out *out, const char *text) { put(out, text, strlen(text)); }
static void putc_(struct out *out, char c) { put(out, &c, 1); }

static unsigned char folded(const unsigned char *translate, unsigned char c) {
	return translate ? translate[c] : c;
}

static void literal(struct out *out, const unsigned char *translate, char c) {
	c = folded(translate, c);
	if (c && strchr(".[\\()*+?{|^$", c)) putc_(out, '\\');
	putc_(out, c);
}

// What the pattern at `at' says under `syntax', and how many bytes it takes; `name' is the byte that names it.
static enum token next_token(const char *pattern, size_t size, size_t at, reg_syntax_t syntax, int *taken, char *name) {
	*taken = 0;
	*name = 0;
	if (at >= size) return END;
	char c = pattern[at];
	int limited = !!(syntax & RE_LIMITED_OPS);
	*taken = 1;
	*name = c;
	if (c == '\\') {
		if (at + 1 >= size) return END;
		c = pattern[at + 1];
		*taken = 2;
		*name = c;
		if (c == '|' && !limited && !(syntax & RE_NO_BK_VBAR)) return ALT;
		if (c >= '1' && c <= '9' && !(syntax & RE_NO_BK_REFS)) return BACKREF;
		if (c && strchr("<>bB`'wWsS", c) && !(syntax & RE_NO_GNU_OPS)) return CLASS;
		if (!(syntax & RE_NO_BK_PARENS)) {
			if (c == '(') return OPEN;
			if (c == ')') return CLOSE;
		}
		if ((syntax & RE_BK_PLUS_QM) && !limited) {
			if (c == '+') return PLUS;
			if (c == '?') return QUESTION;
		}
		if (c == '{' && (syntax & RE_INTERVALS) && !(syntax & RE_NO_BK_BRACES)) return INTERVAL;
		return LITERAL;
	}
	switch (c) {
	case '\n': return syntax & RE_NEWLINE_ALT ? ALT : LITERAL;
	case '|': return !limited && (syntax & RE_NO_BK_VBAR) ? ALT : LITERAL;
	case '*': return STAR;
	case '+': return !limited && !(syntax & RE_BK_PLUS_QM) ? PLUS : LITERAL;
	case '?': return !limited && !(syntax & RE_BK_PLUS_QM) ? QUESTION : LITERAL;
	case '{': return (syntax & RE_INTERVALS) && (syntax & RE_NO_BK_BRACES) ? INTERVAL : LITERAL;
	case '(': return syntax & RE_NO_BK_PARENS ? OPEN : LITERAL;
	case ')': return syntax & RE_NO_BK_PARENS ? CLOSE : LITERAL;
	case '[': return BRACKET;
	case '.': return ANY;
	case '^': return BOL;
	case '$': return EOL;
	default: return LITERAL;
	}
}

// The bracket expression after the '[' at *at, as POSIX writes it: ']' first, '-' last, '^' not first.
static int bracket(struct out *out, const char *pattern, size_t size, size_t *at, reg_syntax_t syntax,
		const unsigned char *translate) {
	size_t i = *at + 1;
	struct out body = { 0 };
	int negated = i < size && pattern[i] == '^', first = 1, close = 0, open = 0, dash = 0, hat = 0;
	i += negated;
	for (;; first = 0) {
		if (i >= size) {
			free(body.text);
			return REG_EBRACK;
		}
		char c = pattern[i];
		if (c == ']' && !first) break;
		if (c == '[' && i + 1 < size && strchr(":.=", pattern[i + 1]) && pattern[i + 1]
				&& (pattern[i + 1] != ':' || (syntax & RE_CHAR_CLASSES))) {
			size_t end = i + 2;
			while (end + 1 < size && !(pattern[end] == pattern[i + 1] && pattern[end + 1] == ']')) end++;
			if (end + 1 >= size) {
				free(body.text);
				return REG_EBRACK;
			}
			put(&body, pattern + i, end + 2 - i);
			i = end + 2;
			continue;
		}
		if (c == '\\' && (syntax & RE_BACKSLASH_ESCAPE_IN_LISTS) && i + 1 < size) {
			c = pattern[++i];
			i++;
			if (c == ']') close = 1;
			else if (c == '[') open = 1;
			else if (c == '-') dash = 1;
			else if (c == '^') hat = 1;
			else putc_(&body, folded(translate, c));
			continue;
		}
		if (c == ']') close = 1;
		// A '[' of its own goes last, where it starts no class.
		else if (c == '[') open = 1;
		else putc_(&body, c == '-' ? '-' : folded(translate, c));
		i++;
	}
	*at = i + 1;
	putc_(out, '[');
	if (negated) putc_(out, '^');
	if (close) putc_(out, ']');
	if (body.text) put(out, body.text, body.length);
	if (negated && (syntax & RE_HAT_LISTS_NOT_NEWLINE)) putc_(out, '\n');
	if (hat) putc_(out, '^');
	if (open) putc_(out, '[');
	if (dash) putc_(out, '-');
	putc_(out, ']');
	free(body.text);
	return 0;
}

// The "{m,n}" after its opening brace, from *at: written to `out' and passed over, or left if it is not one.
static int interval(struct out *out, const char *pattern, size_t size, size_t *at, reg_syntax_t syntax) {
	size_t i = *at;
	long low = -1, high = -1;
	int comma = 0;
	for (; i < size && isdigit((unsigned char)pattern[i]) && low <= RE_DUP_MAX; i++) low = (low < 0 ? 0 : low * 10) + pattern[i] - '0';
	if (i < size && pattern[i] == ',') {
		comma = 1;
		for (i++; i < size && isdigit((unsigned char)pattern[i]) && high <= RE_DUP_MAX; i++) high = (high < 0 ? 0 : high * 10) + pattern[i] - '0';
		if (low < 0) low = 0;
	}
	if (!(syntax & RE_NO_BK_BRACES)) {
		if (i >= size || pattern[i] != '\\') return i >= size ? REG_EBRACE : REG_BADBR;
		i++;
	}
	if (i >= size) return REG_EBRACE;
	if (pattern[i] != '}') return REG_BADBR;
	if (low < 0 || (high >= 0 && high < low)) return REG_BADBR;
	if (low > RE_DUP_MAX || high > RE_DUP_MAX) return REG_ESIZE;
	char text[32];
	int length;
	if (!comma) length = snprintf(text, sizeof text, "{%ld}", low);
	else if (high < 0) length = snprintf(text, sizeof text, "{%ld,}", low);
	else length = snprintf(text, sizeof text, "{%ld,%ld}", low, high);
	put(out, text, length);
	*at = i + 1;
	return 0;
}

// Rewrites `pattern' as an extended expression in `out'; answers 0 or the error.
static int rewrite(struct out *out, const char *pattern, size_t size, reg_syntax_t syntax, const unsigned char *translate) {
	int depth = 0, taken;
	// Whether something is there to repeat, and the repetition already on it.
	int atom = 0;
	// The groups that are open, and those a back reference may name.
	int open_groups[32], closed = 0, groups = 0;
	char repeated = 0, name, ignored;
	for (size_t at = 0; at < size;) {
		enum token token = next_token(pattern, size, at, syntax, &taken, &name);
		if (token == END) return REG_EESCAPE;
		size_t start = at;
		at += taken;
		switch (token) {
		case STAR:
		case PLUS:
		case QUESTION: {
			char mark = token == STAR ? '*' : token == PLUS ? '+' : '?';
			if (!atom) {
				if (syntax & RE_CONTEXT_INVALID_OPS) return REG_BADRPT;
				if (!(syntax & RE_CONTEXT_INDEP_OPS)) goto ordinary;
				continue;
			}
			if (repeated && mark == '*' && (syntax & RE_CONTEXT_INVALID_DUP)) return REG_BADRPT;
			// A repetition of a repetition matches what one of them does.
			if (!repeated) {
				putc_(out, mark);
				repeated = mark;
			} else if (repeated != mark && repeated != '}') {
				out->text[out->length - 1] = repeated = '*';
			}
			continue;
		}
		case INTERVAL: {
			size_t mark = out->length;
			if (repeated && (syntax & RE_CONTEXT_INVALID_DUP)) return REG_BADRPT;
			int error = atom ? interval(out, pattern, size, &at, syntax) : REG_BADRPT;
			if (error) {
				if (atom ? !(syntax & RE_INVALID_INTERVAL_ORD) : (syntax & RE_CONTEXT_INVALID_OPS) != 0) return error;
				out->length = mark;
				goto ordinary;
			}
			repeated = '}';
			continue;
		}
		case ALT:
			putc_(out, '|');
			atom = 0;
			break;
		case OPEN:
			putc_(out, '(');
			if (depth < 32) open_groups[depth] = ++groups;
			depth++;
			atom = 0;
			break;
		case CLOSE:
			if (!depth) {
				if (syntax & RE_UNMATCHED_RIGHT_PAREN_ORD) goto ordinary;
				return REG_ERPAREN;
			}
			putc_(out, ')');
			depth--;
			if (depth < 32 && open_groups[depth] <= 9) closed |= 1 << open_groups[depth];
			atom = 1;
			break;
		case BOL: {
			int here = (syntax & RE_CONTEXT_INDEP_ANCHORS) || start == 0 || (syntax & RE_CARET_ANCHORS_HERE);
			if (!here) {
				// After a group's start or an alternation.
				char before = pattern[start - 1];
				int escaped = start >= 2 && pattern[start - 2] == '\\';
				here = (before == '(' && escaped == !(syntax & RE_NO_BK_PARENS))
					|| (before == '|' && escaped == !(syntax & RE_NO_BK_VBAR))
					|| (before == '\n' && (syntax & RE_NEWLINE_ALT));
			}
			if (!here) goto ordinary;
			putc_(out, '^');
			atom = 0;
			break;
		}
		case EOL: {
			int width;
			enum token after = next_token(pattern, size, at, syntax, &width, &ignored);
			if (!(syntax & RE_CONTEXT_INDEP_ANCHORS) && at < size && after != CLOSE && after != ALT) goto ordinary;
			putc_(out, '$');
			atom = 0;
			break;
		}
		case ANY:
			puts_(out, syntax & RE_DOT_NEWLINE ? "." : "[^\n]");
			atom = 1;
			break;
		case BRACKET: {
			size_t from = start;
			int error = bracket(out, pattern, size, &from, syntax, translate);
			if (error) return error;
			at = from;
			atom = 1;
			break;
		}
		case BACKREF:
			if (!(closed & 1 << (name - '0'))) return REG_ESUBREG;
			putc_(out, '\\');
			putc_(out, name);
			atom = 1;
			break;
		case CLASS:
			atom = 1;
			if (name == 'w') puts_(out, "[_[:alnum:]]");
			else if (name == 'W') puts_(out, "[^_[:alnum:]]");
			else if (name == 's') puts_(out, "[[:space:]]");
			else if (name == 'S') puts_(out, "[^[:space:]]");
			else {
				atom = 0;
				if (name == '`') putc_(out, '^');
				else if (name == '\'') putc_(out, '$');
				else {
					putc_(out, '\\');
					putc_(out, name);
				}
			}
			break;
		default:
		ordinary:
			// An operator read as itself: its last byte is the character.
			literal(out, translate, pattern[start + taken - 1]);
			atom = 1;
			break;
		}
		repeated = 0;
	}
	if (depth) return REG_EPAREN;
	return 0;
}

const char *re_compile_pattern(const char *pattern, size_t size, struct re_pattern_buffer *buffer) {
	static char message[64];
	reg_syntax_t syntax = re_syntax_options;
	struct out out = { 0 };
	unsigned char *translate = buffer->translate;
	char *fastmap = buffer->fastmap;
	puts_(&out, "");
	int error = rewrite(&out, pattern, size, syntax, translate);
	if (!error && out.failed) error = REG_ESPACE;
	regex_t compiled = { 0 };
	if (!error) error = regcomp(&compiled, out.text, REG_EXTENDED | __REG_BACKREFS | (syntax & RE_ICASE ? REG_ICASE : 0));
	free(out.text);
	if (error) {
		regerror(error, &compiled, message, sizeof message);
		return message;
	}
	// As glibc, a buffer compiled before is used again.
	if (buffer->allocated && buffer->buffer) regfree(buffer);
	*buffer = compiled;
	buffer->allocated = 1;
	buffer->translate = translate;
	buffer->fastmap = fastmap;
	buffer->syntax = syntax;
	buffer->no_sub = !!(syntax & RE_NO_SUB);
	buffer->newline_anchor = 1;
	buffer->can_be_null = 1;
	return 0;
}

// Every byte may start a match, which is all a caller may rely on.
int re_compile_fastmap(struct re_pattern_buffer *buffer) {
	if (buffer->fastmap) memset(buffer->fastmap, 1, 256);
	buffer->fastmap_accurate = 1;
	buffer->can_be_null = 1;
	return 0;
}

void re_set_registers(struct re_pattern_buffer *buffer, struct re_registers *regs, unsigned count, regoff_t *starts,
		regoff_t *ends) {
	buffer->regs_allocated = count ? REGS_REALLOCATE : REGS_UNALLOCATED;
	regs->num_regs = count;
	regs->start = count ? starts : 0;
	regs->end = count ? ends : 0;
}

static int fill(struct re_pattern_buffer *buffer, struct re_registers *regs, const regmatch_t *match, size_t found) {
	unsigned need = found + 1;
	if (buffer->regs_allocated != REGS_FIXED) {
		if (buffer->regs_allocated == REGS_UNALLOCATED || regs->num_regs < need) {
			int fresh = buffer->regs_allocated == REGS_UNALLOCATED;
			regoff_t *start = realloc(fresh ? 0 : regs->start, need * sizeof *start);
			if (start) regs->start = start;
			regoff_t *end = realloc(fresh ? 0 : regs->end, need * sizeof *end);
			if (end) regs->end = end;
			if (!start || !end) return -2;
			regs->num_regs = need;
			buffer->regs_allocated = REGS_REALLOCATE;
		}
	}
	for (unsigned i = 0; i < regs->num_regs; i++) {
		regs->start[i] = i < found ? match[i].rm_so : -1;
		regs->end[i] = i < found ? match[i].rm_eo : -1;
	}
	return 0;
}

// The first position from `start' towards `start + range' where a match begins (only `start' when `range' is 0),
// or -1; the match's end goes to *end.
static regoff_t search(struct re_pattern_buffer *buffer, const char *string, regoff_t length, regoff_t start,
		regoff_t range, struct re_registers *regs, regoff_t stop, regoff_t *end) {
	if (start < 0 || start > length) return -1;
	regoff_t limit = range < -start ? 0 : range > length - start ? length : start + range;
	if (stop > length) stop = length;
	if (start > stop) return -1;
	size_t found = buffer->no_sub ? 1 : buffer->re_nsub + 1;
	regmatch_t few[10], *match = found > 10 ? malloc(found * sizeof *match) : few;
	if (!match) return -2;
	unsigned char *copy = 0;
	if (buffer->translate) {
		copy = malloc(stop + 1);
		if (!copy) {
			if (match != few) free(match);
			return -2;
		}
		for (regoff_t i = 0; i < stop; i++) copy[i] = buffer->translate[(unsigned char)string[i]];
		string = (char *)copy;
	}
	int flags = (buffer->not_bol ? REG_NOTBOL : 0) | (buffer->not_eol ? REG_NOTEOL : 0)
		| (buffer->newline_anchor ? __REG_NL_ANCHOR : 0) | (range <= 0 ? __REG_ATSTART : 0);
	regoff_t from = start, result = -1;
	for (;;) {
		int status = __regexec_at(buffer, string, stop, from, found, match, flags);
		if (status == REG_OK) {
			if (range > 0 && match[0].rm_so > limit) break;
			result = match[0].rm_so;
			*end = match[0].rm_eo;
			if (regs && !buffer->no_sub && fill(buffer, regs, match, found)) result = -2;
			break;
		}
		if (status != REG_NOMATCH) {
			result = -2;
			break;
		}
		if (range >= 0 || from <= limit) break;
		from--;
	}
	free(copy);
	if (match != few) free(match);
	return result;
}

regoff_t re_search(struct re_pattern_buffer *buffer, const char *string, regoff_t length, regoff_t start, regoff_t range,
		struct re_registers *regs) {
	regoff_t end;
	return search(buffer, string, length, start, range, regs, length, &end);
}

regoff_t re_match(struct re_pattern_buffer *buffer, const char *string, regoff_t length, regoff_t start,
		struct re_registers *regs) {
	regoff_t end, at = search(buffer, string, length, start, 0, regs, length, &end);
	return at < 0 ? at : end - at;
}

static char *joined(const char *first, regoff_t one, const char *second, regoff_t two) {
	char *both = malloc((size_t)one + two + 1);
	if (!both) return 0;
	if (one) memcpy(both, first, one);
	if (two) memcpy(both + one, second, two);
	return both;
}

regoff_t re_search_2(struct re_pattern_buffer *buffer, const char *first, regoff_t one, const char *second, regoff_t two,
		regoff_t start, regoff_t range, struct re_registers *regs, regoff_t stop) {
	if (one < 0 || two < 0 || stop < 0) return -2;
	char *both = joined(first, one, second, two);
	if (!both) return -2;
	regoff_t end, at = search(buffer, both, one + two, start, range, regs, stop, &end);
	free(both);
	return at;
}

regoff_t re_match_2(struct re_pattern_buffer *buffer, const char *first, regoff_t one, const char *second, regoff_t two,
		regoff_t start, struct re_registers *regs, regoff_t stop) {
	if (one < 0 || two < 0 || stop < 0) return -2;
	char *both = joined(first, one, second, two);
	if (!both) return -2;
	regoff_t end, at = search(buffer, both, one + two, start, 0, regs, stop, &end);
	free(both);
	return at < 0 ? at : end - at;
}
