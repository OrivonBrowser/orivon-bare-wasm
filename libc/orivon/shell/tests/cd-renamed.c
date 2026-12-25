// build: fork
// cd . in a folder that was renamed meanwhile, in the sh a program gets.
#include <stdlib.h>
int main (void)
{
	return system("mkdir old\ncd old\nmv ../old ../new\ncd . 2>/dev/null\necho $?\n"
		"echo \"${PWD##*/}\"\n: > made\necho made $?\nls ../new\ncd ..\nrm new/made\nrmdir new\n") != 0;
}
