// A program is one ordinary user: it cannot become another, and it has an entry of its own without /etc/passwd.
#define _GNU_SOURCE
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <string.h>
#include <unistd.h>
#include "check.h"

int main(void)
{
	uid_t user = getuid();
	gid_t group = getgid();
	CHECK(setuid(user) == 0 && seteuid(user) == 0 && setgid(group) == 0 && setegid(group) == 0, "its own ids are taken");
	errno = 0;
	CHECK(setuid(user + 5) == -1 && errno == EPERM, "setuid: EPERM");
	errno = 0;
	CHECK(seteuid(user + 5) == -1 && errno == EPERM, "seteuid: EPERM");
	errno = 0;
	CHECK(setgid(group + 5) == -1 && errno == EPERM, "setgid: EPERM");
	errno = 0;
	CHECK(setegid(group + 5) == -1 && errno == EPERM, "setegid: EPERM");
	errno = 0;
	CHECK(setgroups(1, &group) == -1 && errno == EPERM, "setgroups: EPERM");
	CHECK(getuid() == user && getgid() == group, "nothing changed");

	errno = 0;
	CHECK(getpwnam("nobody-here") == 0 && errno == 0, "getpwnam of no name: NULL, errno 0");
	errno = 0;
	CHECK(getgrnam("nobody-here") == 0 && errno == 0, "getgrnam of no name: NULL, errno 0");
	errno = 0;
	CHECK(getpwuid(user + 5) == 0 && errno == 0, "getpwuid of no user: NULL, errno 0");

	struct passwd *me = getpwuid(user);
	CHECK(me && me->pw_uid == user && me->pw_gid == group && me->pw_name[0] && me->pw_dir[0] && me->pw_shell[0], "getpwuid of its own user");
	char name[64];
	strncpy(name, me ? me->pw_name : "?", sizeof(name) - 1);
	name[sizeof(name) - 1] = 0;
	CHECK((me = getpwnam(name)) && me->pw_uid == user, "and by name");
	struct group *ours = getgrgid(group);
	CHECK(ours && ours->gr_gid == group && ours->gr_name[0] && ours->gr_mem && !ours->gr_mem[0], "getgrgid of its own group");
	struct passwd entry, *found;
	struct group record, *kind;
	char room[512];
	CHECK(getpwuid_r(user, &entry, room, sizeof(room), &found) == 0 && found && strcmp(found->pw_name, name) == 0, "getpwuid_r");
	CHECK(getgrgid_r(group, &record, room, sizeof(room), &kind) == 0 && kind && kind->gr_gid == group && !kind->gr_mem[0], "getgrgid_r");
	CHECK(getpwnam_r("nobody-here", &entry, room, sizeof(room), &found) == 0 && !found, "getpwnam_r of no name: 0 and NULL");
	DONE();
}
