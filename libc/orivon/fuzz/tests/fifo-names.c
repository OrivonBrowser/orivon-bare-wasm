// covers: f:mkfifo f:realpath f:link f:readlink f:mkdir
// A FIFO has a path and takes a second name as a file does, and mkdir takes no setuid or setgid from its mode.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <string.h>
static void say(const char*w,long r){printf("%s: %ld %s\n",w,r,r?strerror(errno):"");}
int main(){umask(022);mkdir("g",0755);mkdir("d",0755);unlink("g/h");unlink("x");unlink("d/s");
 say("mkfifo",mkfifo("g/h",0600));
 char*r=realpath("g/h",0);printf("realpath: %s\n",r?"ok":strerror(errno));
 say("access",access("g/h",F_OK));
 say("link fifo",link("g/h","x"));
 struct stat s; say("stat x",stat("x",&s)); printf("fifo %d nlink %d\n",S_ISFIFO(s.st_mode),(int)s.st_nlink);
 say("symlink to fifo",symlink("../g/h","d/s")); r=realpath("d/s",0); printf("realpath link: %s\n",r?"ok":strerror(errno));
 say("chmod",chmod("g/h",0640));
 say("rename",rename("g/h","g/i"));
 say("mkdir 2755",mkdir("m",02755)); stat("m",&s); printf("%o\n",s.st_mode&07777);
 unlink("x");rmdir("m");/* A link never takes a FIFO's name, and reading it with O_TRUNC leaves it a reader alone. */
 close(open("plain",O_CREAT|O_WRONLY,0600));
 say("link onto a fifo",link("plain","g/i"));
 int in=open("g/i",O_RDONLY|O_TRUNC|O_NONBLOCK); printf("access mode %d\n",fcntl(in,F_GETFL)&O_ACCMODE); close(in);
 unlink("plain");unlink("x");unlink("d/s");unlink("g/i");rmdir("g");rmdir("d");return 0;}
