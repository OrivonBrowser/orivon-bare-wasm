// build: fork
// A child that stops itself, is told to go on and ends at once: its parent, which waits for its going on right after the
// signal, hears of it first and of the end after it, as good as every time. A parent that comes much later hears of the end alone.
// covers: f:waitpid o:WCONTINUED o:WUNTRACED
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static void many(const char *how, int count, int late) {
  int went = 0, ended = 0, other = 0, stopped = 0;
  for (int i = 0; i < count; i++) {
    int status;
    pid_t child = fork();
    if (!child) {
      raise(SIGSTOP);
      _exit(3);
    }
    waitpid(child, &status, WUNTRACED);
    stopped += WIFSTOPPED(status);
    kill(child, SIGCONT);
    if (late) usleep(late);
    waitpid(child, &status, WCONTINUED);
    if (WIFCONTINUED(status)) went++, waitpid(child, &status, 0);
    if (WIFEXITED(status) && WEXITSTATUS(status) == 3) ended++;
    else other++;
  }
  printf("%s: stopped %d, ended %d, else %d, heard of going on: %s\n", how, stopped, ended, other,
    went == 0 ? "never" : went >= count * 9 / 10 ? "nearly always" : "at times");
}

int main(void) {
  many("at once", 100, 0);
  many("later", 5, 300000);
  return 0;
}
