// A program linked without shared libraries looks functions of the C library up by name, as GtkBuilder does with the names in a file it carries:
// one it calls, ones it only names, one of its own that takes the place of the library's, and one there is not.
// flags: -O1
// native: -rdynamic
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A file in the program: the names stand between quotes and between marks.
static const char ui[] = "<interface><closure type='gboolean' function='strcasecmp'/><signal name=\"clicked\" handler=\"strrev_own\"/><function>strpbrk</function></interface>";

// The program's own is what everybody finds.
char *strfry(char *s) { return strcpy(s, "own"); }
__attribute__((used)) int strrev_own(void) { return 7; }

static void *named(const char *name, size_t length) {
	char copy[64] = "";
	memcpy(copy, name, length);
	return dlsym(RTLD_DEFAULT, copy);
}
static void *between(const char *before, char after) {
	const char *from = strstr(ui, before) + strlen(before);
	return named(from, strchr(from, after) - from);
}
static int by_number(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static void *in_thread(void *a) { return dlsym(RTLD_DEFAULT, a); }

int main(void) {
	char *(*dup)(const char *) = dlsym(RTLD_DEFAULT, "strdup");
	char *copy = dup ? dup("a copy") : NULL;
	void (*release)(void *) = dlsym(RTLD_DEFAULT, "free");
	printf("strdup: %s\n", copy ? copy : "none");
	if (release) release(copy);
	int (*compare)(const char *, const char *) = between("function='", '\'');
	printf("strcasecmp: %d\n", compare ? compare("Ab", "aB") : -99);
	int (*own)(void) = between("handler=\"", '"');
	printf("own: %d\n", own ? own() : -99);
	char *(*pick)(const char *, const char *) = between("<function>", '<');
	printf("strpbrk: %s\n", pick ? pick("find xy", "x") : "none");
	void (*sort)(void *, size_t, size_t, int (*)(const void *, const void *)) = dlsym(RTLD_DEFAULT, "qsort");
	int numbers[] = {3, 1, 2};
	if (sort) sort(numbers, 3, sizeof *numbers, by_number);
	printf("qsort: %d %d %d\n", numbers[0], numbers[1], numbers[2]);
	void *self = dlopen(NULL, RTLD_NOW);
	size_t (*again)(const char *) = self ? dlsym(self, "strlen") : NULL;
	printf("strlen: %zu\n", again ? again("four") : 99);
	char room[8] = "xxx";
	char *(*fry)(char *) = dlsym(RTLD_DEFAULT, "strfry");
	printf("strfry: %s %d\n", fry ? fry(room) : "none", fry == strfry);
	pthread_t thread; void *found = NULL;
	pthread_create(&thread, NULL, in_thread, "strtol"); pthread_join(thread, &found);
	printf("in a thread: %ld\n", found ? ((long (*)(const char *, char **, int))found)("42", NULL, 10) : -1);
	dlerror();
	void *none = dlsym(RTLD_DEFAULT, "no_such_function");
	const char *said = dlerror();
	printf("none: %d %s\n", none == NULL, said && strstr(said, "undefined symbol: no_such_function") ? "named" : "not named");
	return 0;
}
