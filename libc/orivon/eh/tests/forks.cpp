// build: fork
// fork and vfork inside a try, inside a catch and while a stack unwinds.
#include <cstdio>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>

static int status_of(pid_t child) {
  int status = 0;
  waitpid(child, &status, 0);
  return WIFEXITED(status) ? WEXITSTATUS(status) : 100 + WTERMSIG(status);
}

struct ForksWhenDropped {
  ~ForksWhenDropped() {
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) _exit(4);
    printf("destructor's child %d\n", status_of(child));
  }
};

static pid_t split() {
  fflush(stdout);
  return fork();
}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  try {
    pid_t child = split();
    if (child == 0) throw std::runtime_error("in the child");
    printf("child of a try %d\n", status_of(child));
  } catch (const std::exception &e) {
    printf("%s\n", e.what());
    _exit(2);
  }

  try { throw 5; } catch (int v) {
    pid_t child = split();
    if (child == 0) {
      try { throw; } catch (int w) { printf("child rethrows %d\n", w); }
      _exit(v);
    }
    printf("child of a catch %d\n", status_of(child));
  }

  try { ForksWhenDropped drop; throw 9; } catch (int v) { printf("still %d\n", v); }

  for (int i = 0; i < 3; i++) {
    try {
      pid_t child = split();
      if (child == 0) throw i + 1;
      printf("round %d child %d\n", i, status_of(child));
    } catch (int v) { _exit(v * 10); }
  }

  try {
    fflush(stdout);
    pid_t child = vfork();
    if (child == 0) _exit(6);
    printf("vfork %d\n", status_of(child));
    throw 12;
  } catch (int v) { printf("after vfork %d\n", v); }

  try {
    pid_t child = split();
    if (child == 0) {
      pid_t again = split();
      if (again == 0) throw 'g';
      _exit(status_of(again));
    }
    printf("grandchild %d\n", status_of(child));
  } catch (char c) { _exit(c == 'g' ? 33 : 1); }
  return 0;
}
