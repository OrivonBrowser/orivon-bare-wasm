// build: fork
// What date prints is read back by date -d, zone name and all; a lone % stays.
#include <stdlib.h>
int main (void)
{
	return system("export TZ=Europe/Rome LC_ALL=C\n"
		"for at in 1750000000 1767000000; do s=$(date -d @$at); echo \"$s\"; date -d \"$s\" +%s; done\n"
		"date -d @0 +'%Y 100%'\n"
		"date -d @0 +'%J|'\n") != 0;
}
