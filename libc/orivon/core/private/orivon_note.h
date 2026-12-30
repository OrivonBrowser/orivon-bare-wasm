/* What the library does otherwise than Linux is said on the page's console, where a developer looks, and never on a
 * descriptor of the program's: its stderr is compared, piped and parsed. */
#ifndef ORIVON_NOTE_H
#define ORIVON_NOTE_H
#include <stddef.h>

/* `line` has no newline. errno stays as it is. */
void __orivon_note(const char *line, size_t length);

/* Said once for each place in the source. */
#define ORIVON_NOTE(text) do { \
    static _Bool __said; \
    if (!__said) { __said = 1; __orivon_note(text, sizeof(text) - 1); } \
  } while (0)
#endif
