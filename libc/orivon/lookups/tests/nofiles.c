// covers: f:getpwnam f:getpwuid f:getgrnam f:getgrgid f:getpwent f:getlogin
// What a program that ships no account files finds: the table says nobody, and that getlogin still answers.
// linux: no, a Linux computer has the files
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void) {
	struct passwd *p = getpwnam("root");
	printf("root %s\n", p ? p->pw_dir : "none");
	p = getpwuid(getuid());
	printf("own %s %s %s\n", p ? p->pw_name : "none", p ? p->pw_dir : "-", p ? p->pw_shell : "-");
	p = getpwnam("nobody");
	printf("nobody %s\n", p ? "found" : "none");
	struct group *g = getgrgid(getgid());
	printf("own group %s\n", g ? g->gr_name : "none");
	g = getgrnam("root");
	printf("group root %s\n", g ? "found" : "none");
	int n = 0;
	setpwent();
	while (n < 10 && (p = getpwent())) n++;
	printf("users %d\n", n);
	char *l = getlogin();
	printf("login %s\n", l ? l : "none");
	printf("USER %s HOME %s\n", getenv("USER") ? getenv("USER") : "unset", getenv("HOME") ? getenv("HOME") : "unset");
	return 0;
}
