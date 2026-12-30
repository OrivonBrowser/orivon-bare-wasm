// readdir_r fills every field of the caller's entry, those behind the name too: programs copy d_reclen bytes of it.
// covers: f:readdir_r
#define _GNU_SOURCE
#include <dirent.h>
#include <stdio.h>
#include <string.h>

int main(void) {
	static union { struct dirent entry; char room[sizeof(struct dirent) + 256]; } one;
	struct dirent *result;
	DIR *here = opendir(".");
	int seen = 0, sound = 1;
	for (;;) {
		memset(&one, 0xff, sizeof one);
		if (readdir_r(here, &one.entry, &result) || !result) break;
		seen++;
		sound = sound && one.entry.d_reclen > strlen(one.entry.d_name) && one.entry.d_reclen <= sizeof one.entry && one.entry.d_off != -1;
	}
	printf("entries %d, lengths and places set %d\n", seen >= 2, sound);
	return 0;
}
