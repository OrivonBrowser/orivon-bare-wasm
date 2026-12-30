// system(): the shell's status, its environment, its working folder, and the signals held while it runs.
// covers: f:sigismember f:system
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static void show(const char *cmd)
{
	fflush(stdout);
	int status = system(cmd);
	if (WIFEXITED(status)) printf("[exit %d]\n", WEXITSTATUS(status));
	else if (WIFSIGNALED(status)) printf("[signal %d]\n", WTERMSIG(status));
	else printf("[status %d]\n", status);
}

static void on(int n) { (void)n; }

int main(void)
{
	printf("shell there: %d\n", system(NULL) != 0);
	show("echo one two");
	show("exit 3");
	setenv("GREETING", "hello there", 1);
	show("echo \"$GREETING\"");
	show("nosuchprogram-x 2>/dev/null");
	show("kill -TERM $$");
	show("x=0; for i in 1 2 3; do x=$((x+i)); done; echo $x");
	show("printf 'b\\na\\n' | sort | tr a-z A-Z");
	show("mkdir d && cd d && : > f && ls && cd .. && rm -r d && echo gone");
	show("cat <<END\nfrom a here-document\nEND");
	show("echo $(basename /a/b/c.txt .txt) $(dirname /a/b/c)");
	show("echo err >&2; echo out");
	show("(exit 7)");
	show("true && echo yes || echo no");
	signal(SIGINT, on);
	show("echo held");
	struct sigaction sa;
	sigaction(SIGINT, NULL, &sa);
	printf("handler back: %d\n", sa.sa_handler == on);
	sigset_t set;
	sigprocmask(SIG_BLOCK, NULL, &set);
	printf("SIGCHLD blocked after: %d\n", sigismember(&set, SIGCHLD));
	return 0;
}
