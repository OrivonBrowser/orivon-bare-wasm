// build: fork
// The carried utilities where they end through a handler of their own (at exit, or on a signal), judged by this
// computer's: dd with a seek, dd told to report by a signal, sed and patch writing a file in place, ps and top.
// covers: f:chdir
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static const char *scripts[] = {
	"dd if=/dev/zero of=f seek=10k count=1 2>/dev/null; echo $?; wc -c < f",
	"dd if=/dev/zero of=f bs=1k count=4 status=noxfer 2>&1; echo $?",
	"echo abc > f; dd if=f of=g conv=notrunc seek=1 bs=1 2>/dev/null; echo $?; od -c g",
	"mkfifo p; dd if=p of=g status=none & d=$!; exec 3>p; sleep 0.3; kill -USR1 $d 2>/dev/null; sleep 0.3; echo x >&3; exec 3>&-; wait $d; echo $?; cat g; rm p",
	"echo aaa > f; sed -i s/a/b/g f; echo $?; cat f",
	"printf 'x\\ny\\n' > f; sort -o f -r f; echo $?; cat f",
	"ps -p $$ >/dev/null; echo $?",
	// The shell's own test of a file's type.
	"mkfifo p; test -p p; echo $?; test -S p; echo $?; test -p /dev/null; echo $?; rm p",
	"rm -f f g; echo done",
};

int main(void)
{
	if (chdir("/tmp")) return 1;
	for (size_t i = 0; i < sizeof scripts / sizeof *scripts; i++) {
		printf("== %zu\n", i);
		fflush(stdout);
		int s = system(scripts[i]);
		printf("-- %d\n", s >> 8);
		fflush(stdout);
	}
	return 0;
}
