// IFTODT() is handed a whole st_mode: ls and find ask it for the kind of the file they were named.
// covers: f:lstat
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static void show(const char *path)
{
	struct stat st;
	if (lstat(path, &st)) { perror(path); return; }
	int type = IFTODT(st.st_mode);
	printf("%s: %s\n", path, type == DT_DIR ? "dir" : type == DT_REG ? "file" : type == DT_LNK ? "link" : type == DT_CHR ? "device" : "other");
}

int main(void)
{
	mkdir("d", 0755);
	close(open("f", O_CREAT | O_WRONLY, 0640));
	symlink("f", "l");
	show("d");
	show("f");
	show("l");
	show("/dev/null");
	return 0;
}
