// build: fork
// host: --argv0 by-name --path /orivon-linux/app.wasm
// env: BY_NAME=1
// covers: f:execvp f:execlp f:posix_spawnp f:popen f:system p:/proc/self/exe
// A program started by a bare name, as a shell starts what PATH finds and as a page starts its program: it finds itself by argv[0], by PATH and
// by /proc/self/exe, and each of them starts it again.
#include <errno.h>
#include <limits.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
extern char *program_invocation_name, *program_invocation_short_name;
static void yes(const char *what, int is) { printf("%s: %s\n", what, is ? "yes" : "no"); fflush(stdout); }

/* What g_find_program_in_path, QStandardPaths::findExecutable and which(1) do. */
static char *search(const char *name) {
  static char at[PATH_MAX];
  const char *path = getenv("PATH");
  struct stat st;
  for (const char *p = path ? path : "/bin:/usr/bin"; ; p++) {
    int n = strcspn(p, ":");
    snprintf(at, sizeof at, "%.*s/%s", n, p, name);
    if (access(at, X_OK) == 0 && stat(at, &st) == 0 && S_ISREG(st.st_mode)) return at;
    p += n;
    if (!*p) return 0;
  }
}
static void ended(const char *what, pid_t p) {
  int s = -1;
  if (p < 0 || waitpid(p, &s, 0) != p) { printf("%s: wait: %s\n", what, strerror(errno)); return; }
  printf("%s: %d\n", what, WIFEXITED(s) ? WEXITSTATUS(s) : -WTERMSIG(s));
  fflush(stdout);
}
static const char *exe(void) {
  static char to[PATH_MAX];
  ssize_t n = readlink("/proc/self/exe", to, sizeof to - 1);
  to[n < 0 ? 0 : n] = 0;
  return to;
}

int main(int argc, char **argv) {
  if (argc > 2 && !strcmp(argv[1], "child")) {
    printf("  started by %s as %s\n", argv[2], argv[0][0] == '/' ? "a path" : argv[0]);
    if (argc > 3) yes("  the same file", !strcmp(exe(), argv[3]));
    return 7;
  }
  if (strchr(argv[0], '/')) {
    /* As a shell would, from a folder of PATH. */
    char path[2 * PATH_MAX];
    mkdir("bin", 0755);
    system("cp /proc/$PPID/exe bin/by-name");
    snprintf(path, sizeof path, "%s/bin:/usr/local/bin:/usr/bin:/bin", getcwd((char[PATH_MAX]){0}, PATH_MAX));
    setenv("PATH", path, 1);
    execlp("by-name", "by-name", (char *)0);
    return 9;
  }
  printf("argv[0] %s, %s, %s\n", argv[0], program_invocation_name, program_invocation_short_name);
  char *me = strdup(exe()), *found = search(argv[0]);
  yes("exe is a path", me[0] == '/');
  yes("exe runs", access(me, X_OK) == 0);
  yes("found in PATH", found != 0);
  if (found) {
    struct stat a, b;
    yes("an absolute path", found[0] == '/');
    yes("as long as exe", stat(found, &a) == 0 && stat(me, &b) == 0 && a.st_size == b.st_size && a.st_size > 1000);
    char x[64], y[64];
    FILE *f = fopen(found, "r"), *g = fopen(me, "r");
    yes("the same bytes", f && g && fread(x, 1, 64, f) == 64 && fread(y, 1, 64, g) == 64 && !memcmp(x, y, 64));
    if (f) fclose(f);
    if (g) fclose(g);
  }
  char *again[] = { argv[0], "child", 0, me, 0 };
  pid_t p;
  again[2] = "execvp";
  if ((p = fork()) == 0) { execvp(argv[0], again); perror("execvp"); _exit(1); }
  ended("execvp", p);
  if ((p = fork()) == 0) { execlp(argv[0], argv[0], "child", "execlp", me, (char *)0); _exit(1); }
  ended("execlp", p);
  again[2] = "posix_spawnp"; p = -1;
  int e = posix_spawnp(&p, argv[0], 0, 0, again, environ);
  printf("posix_spawnp %s\n", strerror(e));
  ended("posix_spawnp", p);
  again[2] = "the path PATH gave"; p = -1;
  e = found ? posix_spawn(&p, found, 0, 0, again, environ) : ENOENT;
  printf("posix_spawn %s\n", strerror(e));
  ended("posix_spawn", p);
  again[2] = "exe"; p = -1;
  e = posix_spawn(&p, "/proc/self/exe", 0, 0, again, environ);
  ended("posix_spawn of /proc/self/exe", p);
  char line[2 * PATH_MAX];
  snprintf(line, sizeof line, "%s child 'a shell' '%s'", argv[0], me);
  int s = system(line);
  printf("system: %d\n", WEXITSTATUS(s)); fflush(stdout);
  FILE *f = popen("command -v by-name > /dev/null && by-name child popen", "r");
  while (f && fgets(line, sizeof line, f)) fputs(line, stdout);
  printf("popen: %d\n", f ? WEXITSTATUS(pclose(f)) : -1); fflush(stdout);
  again[2] = "another folder";
  mkdir("deep", 0755);
  if (chdir("deep") == 0 && (p = fork()) == 0) { execvp(argv[0], again); _exit(1); }
  ended("from another folder", p);
  if ((p = fork()) == 0) { execvp("by-nam", again); _exit(errno == ENOENT ? 3 : 4); }
  ended("a name that is not there", p);
  if ((p = fork()) == 0) { execv("./by-name", again); _exit(errno == ENOENT ? 3 : 4); }
  ended("not in the working folder", p);
  return 0;
}
