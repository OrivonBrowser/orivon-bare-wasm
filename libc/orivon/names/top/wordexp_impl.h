#include <stddef.h>
#include <wordexp.h>

struct text {
	char *bytes;
	size_t length, size;
	int failed;
};

struct field {
	struct text plain, pattern;
	int present, wild;
};

struct run {
	wordexp_t *out;
	int flags, after_space;
	struct field field;
};

// Where expanded bytes go: the fields of the result, or a text of their own (with `pattern`, one that fnmatch reads).
struct sink {
	struct text *text;
	int pattern;
};

enum from { LITERAL, QUOTED, EXPANDED };

hidden int __wordexp_emit(struct run *, struct sink *, char, enum from);
hidden int __wordexp_value(struct run *, struct sink *, const char *, int quoted);
hidden int __wordexp_expand(struct run *, struct sink *, const char *, const char *end, int quoted, enum from);
hidden const char *__wordexp_match(const char *, const char *end, char close);
hidden const char *__wordexp_word(const char *, const char *end);
hidden const char *__wordexp_dollar(struct run *, struct sink *, const char *, const char *end, int quoted, int *error);
hidden int __wordexp_command(struct run *, struct sink *, const char *, const char *end, int quoted, int backquoted);
hidden int __wordexp_sum(const char *, long long *, int flags);
