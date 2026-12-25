// A folder that may be read and not searched: its listing still says which names are folders, and looking inside is refused.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
	mkdir("outer", 0755);
	mkdir("outer/folder", 0755);
	close(open("outer/file", O_CREAT | O_WRONLY, 0644));
	chmod("outer", 0644);
	struct dirent **names;
	int n = scandir("outer", &names, 0, alphasort);
	for (int i = 0; i < n; i++)
		printf("%s %s\n", names[i]->d_name, names[i]->d_type == DT_DIR ? "folder" : names[i]->d_type == DT_REG ? "file" : "other");
	DIR *inner = opendir("outer/folder");
	printf("inside: %s\n", inner ? "open" : strerror(errno));
	chmod("outer", 0755);
	return 0;
}
