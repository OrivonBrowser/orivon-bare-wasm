// The exceptions build's opt-in: fork, for a child that only execs or leaves.
// flags: -D_WASI_FORK_AS_VFORK
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  int ends[2], status = 0;
  pipe(ends);
  pid_t child = fork();
  if (child == 0) {
    dup2(ends[1], 1);
    close(ends[0]);
    write(1, "from the child", 14);
    _exit(4);
  }
  close(ends[1]);
  char text[32] = { 0 };
  read(ends[0], text, sizeof text - 1);
  waitpid(child, &status, 0);
  printf("%s, ended with %d\n", text, WEXITSTATUS(status));
  child = fork();
  if (child == 0) { execl("/nothing", "nothing", (char *)0); _exit(127); }
  waitpid(child, &status, 0);
  printf("exec that fails: %d\n", WEXITSTATUS(status));
  return 0;
}
