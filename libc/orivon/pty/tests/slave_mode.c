// What the owner sets as the mode of a terminal stays, by name and by descriptor.
// covers: f:fstat f:open f:posix_openpt f:ptsname f:stat f:unlockpt
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
int main(void){struct stat st;int m=posix_openpt(O_RDWR|O_NOCTTY);unlockpt(m);const char*n=ptsname(m);stat(n,&st);chmod(n,0600);struct stat a,b;stat(n,&a);int s=open(n,O_RDWR|O_NOCTTY);fstat(s,&b);printf("mode kept after chmod: %o %o\n",a.st_mode&0777,b.st_mode&0777);return 0;}
