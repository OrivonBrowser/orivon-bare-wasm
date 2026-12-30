// build: fork
// Two popen streams to write to, closed in the order they were opened: the second command must hold no end of the first
// one's pipe, or the first never reads its end and pclose waits for ever.
// covers: f:fgets f:pclose
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
	FILE *one = popen("wc -c > one.txt", "w"), *two = popen("cat > two.txt", "w");
	if (!one || !two) return 1;
	fputs("abc\n", one);
	fputs("def\n", two);
	int first = pclose(one), second = pclose(two);
	printf("closed %d %d\n", WEXITSTATUS(first), WEXITSTATUS(second));
	for (int i = 0; i < 2; i++) {
		char line[32] = "";
		FILE *f = fopen(i ? "two.txt" : "one.txt", "r");
		if (f && fgets(line, sizeof line, f)) fputs(line, stdout);
		if (f) fclose(f);
	}
	// A third one, after the others are gone, still works.
	FILE *back = popen("echo again", "r");
	char line[32] = "";
	if (back && fgets(line, sizeof line, back)) fputs(line, stdout);
	printf("closed %d\n", back ? pclose(back) : -1);
	return 0;
}
