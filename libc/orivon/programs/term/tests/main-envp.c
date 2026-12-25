// env: GREETING=hello
// args: one two
// A main of three parameters, as shells and init programs declare it.
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv, char **envp)
{
	int found = 0;
	for (; *envp; envp++) found |= !strcmp(*envp, "GREETING=hello");
	printf("%d %s %s %d\n", argc, argv[1], argv[2], found);
	return 0;
}
