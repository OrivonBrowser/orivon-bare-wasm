// build: eh
// flags: -std=c11 -U_GNU_SOURCE -fno-builtin -O1
// covers: f:fopen f:pthread_create f:qsort f:getenv
// Functions and variables of the program's own under names the library has too. On Linux the library never calls a program's function: its
// streams, its files, its threads and its memory work on beside a read, a close or a rename that mean something else.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int setenv(const char *, const char *, int);
static int called;
#define OWN(name) __attribute__((noinline)) void name(void *a, double b) { (void)a, called += b != 0; }
OWN(read) OWN(close) OWN(rename_all) OWN(readlink) OWN(rmdir) OWN(fstat) OWN(select) OWN(sigprocmask) OWN(isatty) OWN(waitpid) OWN(getcwd) OWN(posix_spawn) OWN(pread)
// The same types as the library's, and answers no caller could use.
int open(const char *name, int how, ...) { (void)name, (void)how; called++; return -7; }
long lseek(int fd, long at, int from) { (void)fd, (void)at, (void)from; called++; return -7; }
int unlink(const char *name) { (void)name; called++; return -7; }
int sigaction(int s, const void *new, void *old) { (void)s, (void)new, (void)old; called++; return -7; }
char *strdup(const char *s) { (void)s; called++; return NULL; }
long writev(int fd, const void *v, int n) { (void)fd, (void)v, (void)n; called++; return -7; }
int access[3] = {1, 2, 3}; const char *link[] = {"one", "two"}; double mkdir = 2.5; struct { int x, y; } write = {4, 5}; int dup, pipe_, kill = 9, fcntl = 8, stat = 7, poll = 6;
static void *thread(void *p) { char *m = malloc(70000); strcpy(m, p); return m; }
static int compare(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
int main(void) {
	char line[100] = ""; FILE *f = fopen("notes.txt", "w"); if (!f) return puts("no file"); fprintf(f, "%d %s %.2f\n", 5, "words", 2.5); fclose(f);
	f = fopen("notes.txt", "r+"); fseek(f, 2, SEEK_SET); fgets(line, sizeof line, f); printf("read back %s", line); fclose(f);
	printf("renamed %d", rename("notes.txt", "kept.txt")); f = fopen("kept.txt", "r"); printf(" %d", f != NULL); if (f) fclose(f); printf(" removed %d\n", remove("kept.txt"));
	f = tmpfile(); fputs("temporary", f); rewind(f); fgets(line, sizeof line, f); puts(line); fclose(f);
	pthread_t t; void *got; pthread_create(&t, NULL, thread, "from a thread"); pthread_join(t, &got); puts(got); free(got);
	int v[] = {3, 1, 2}; qsort(v, 3, sizeof *v, compare); printf("sorted %d%d%d\n", v[0], v[1], v[2]); setenv("OWN", "set", 1); printf("%s\n", getenv("OWN")); fflush(stdout);
	printf("the library called %d of ours\n", called); read(line, 1); close(line, 1); printf("we called %d\n", called);
	printf("%d %s %g %d %d %d %d %d\n", access[2], link[1], mkdir, write.y, kill, fcntl, stat, poll);
	return open("x", 0) + 8;
}
