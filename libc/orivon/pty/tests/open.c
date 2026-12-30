// What a program does to make a pseudo terminal, and what it can ask of one.
// covers: f:cfgetospeed f:chown f:ctermid f:getuid f:grantpt f:ioctl f:isatty f:open f:openpty f:ptsname f:ptsname_r f:tcdrain f:tcflow f:tcflush
// covers: f:tcgetattr f:tcsendbreak f:tcsetattr f:ttyname f:ttyname_r f:unlockpt
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#include <utmp.h>

static const char *err(int r) { return r < 0 ? strerror(errno) : "ok"; }
static int pts(const char *n) { return n && !strncmp(n, "/dev/pts/", 9); }

int main(void)
{
	int m = posix_openpt(O_RDWR | O_NOCTTY);
	printf("posix_openpt %s isatty %d\n", err(m), isatty(m));
	char name[64];
	int r = ptsname_r(m, name, sizeof name);
	printf("ptsname_r %d pts %d same %d\n", r, pts(name), !strcmp(name, ptsname(m)));
	printf("ptsname_r short %d\n", ptsname_r(m, name, 4) == ERANGE);
	ptsname_r(m, name, sizeof name);
	int locked = open(name, O_RDWR | O_NOCTTY);
	printf("open locked: %s\n", locked < 0 ? (errno == EIO ? "EIO" : "other") : "ok");
	printf("grantpt %s unlockpt %s\n", err(grantpt(m)), err(unlockpt(m)));
	int s = open(name, O_RDWR | O_NOCTTY);
	printf("open %s isatty %d\n", err(s), isatty(s));
	printf("ttyname ok %d\n", !strcmp(ttyname(s), name));
	char small[3];
	printf("ttyname_r short %d\n", ttyname_r(s, small, sizeof small) == ERANGE);
	struct stat a, b;
	stat(name, &a); fstat(s, &b);
	printf("chr %d %d same node %d\n", S_ISCHR(a.st_mode), S_ISCHR(b.st_mode), a.st_ino == b.st_ino && a.st_rdev == b.st_rdev);
	// sshd gives the terminal to the one logging in: who opened it owns it, and nobody else reads it.
	printf("own %d others %d chown %s\n", a.st_uid == getuid(), (a.st_mode & 057) != 0, err(chown(name, getuid(), -1)));
	printf("lseek %s\n", lseek(s, 0, SEEK_CUR) < 0 ? "refused" : "0");

	struct termios t;
	printf("tcgetattr %s\n", err(tcgetattr(s, &t)));
	printf("iflag icrnl %d ixon %d\n", !!(t.c_iflag & ICRNL), !!(t.c_iflag & IXON));
	printf("oflag opost %d onlcr %d\n", !!(t.c_oflag & OPOST), !!(t.c_oflag & ONLCR));
	printf("lflag isig %d icanon %d echo %d echoe %d echok %d echoctl %d echoke %d iexten %d echonl %d\n",
		!!(t.c_lflag & ISIG), !!(t.c_lflag & ICANON), !!(t.c_lflag & ECHO), !!(t.c_lflag & ECHOE), !!(t.c_lflag & ECHOK),
		!!(t.c_lflag & ECHOCTL), !!(t.c_lflag & ECHOKE), !!(t.c_lflag & IEXTEN), !!(t.c_lflag & ECHONL));
	printf("cc %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", t.c_cc[VINTR], t.c_cc[VQUIT], t.c_cc[VERASE], t.c_cc[VKILL], t.c_cc[VEOF], t.c_cc[VTIME], t.c_cc[VMIN],
		t.c_cc[VSTART], t.c_cc[VSTOP], t.c_cc[VSUSP], t.c_cc[VEOL], t.c_cc[VREPRINT], t.c_cc[VWERASE], t.c_cc[VLNEXT]);
	cfsetspeed(&t, B9600);
	tcsetattr(s, TCSANOW, &t);
	struct termios u; tcgetattr(m, &u);
	printf("master sees speed %d\n", cfgetospeed(&u) == B9600);

	struct winsize w = { 33, 101, 0, 0 };
	printf("swinsz %s\n", err(ioctl(m, TIOCSWINSZ, &w)));
	struct winsize g = { 0 };
	ioctl(s, TIOCGWINSZ, &g);
	printf("winsz %d %d\n", g.ws_row, g.ws_col);
	ioctl(m, TIOCGWINSZ, &g);
	printf("master winsz %d %d\n", g.ws_row, g.ws_col);

	printf("flush %s flow %s drain %s break %s\n", err(tcflush(s, TCIOFLUSH)), err(tcflow(s, TCOON)), err(tcdrain(s)), err(tcsendbreak(s, 0)));
	int n;
	printf("TIOCSTI %s\n", ioctl(s, TIOCSTI, "x") < 0 ? "refused" : "ok");
	printf("TIOCMGET %s\n", ioctl(s, TIOCMGET, &n) < 0 ? (errno == ENOTTY ? "ENOTTY" : "other") : "ok");
	printf("TIOCOUTQ %s\n", err(ioctl(s, TIOCOUTQ, &n)));
	printf("FIONREAD %s %d\n", err(ioctl(s, FIONREAD, &n)), n);

	int p[2]; pipe(p);
	printf("pipe tcgetattr: %s\n", tcgetattr(p[0], &t) < 0 && errno == ENOTTY ? "ENOTTY" : "other");
	printf("pipe winsz: %s\n", ioctl(p[0], TIOCGWINSZ, &g) < 0 && errno == ENOTTY ? "ENOTTY" : "other");
	int f = open("plain", O_CREAT | O_RDWR, 0600);
	printf("file tcsetattr: %s isatty %d %s\n", tcsetattr(f, TCSANOW, &u) < 0 && errno == ENOTTY ? "ENOTTY" : "other", isatty(f), errno == ENOTTY ? "ENOTTY" : "other");
	printf("closed: %s\n", tcgetattr(987, &t) < 0 && errno == EBADF ? "EBADF" : "other");
	printf("ttyname pipe: %d\n", ttyname(p[0]) == NULL && errno == ENOTTY);
	printf("ptsname of a slave: %d\n", ptsname(s) == NULL && errno == ENOTTY);
	printf("ctermid %s\n", ctermid(NULL));
	printf("ttyslot %d\n", ttyslot());

	int om, os;
	printf("openpty %s\n", err(openpty(&om, &os, name, &u, &w)));
	ioctl(os, TIOCGWINSZ, &g);
	printf("openpty name %d winsz %d %d speed %d second %d\n", pts(name), g.ws_row, g.ws_col, cfgetospeed(&u) == B9600, strcmp(name, ptsname(m)) != 0);
	int peer = ioctl(om, TIOCGPTPEER, O_RDWR | O_NOCTTY);
	printf("TIOCGPTPEER %d isatty %d same %d\n", peer >= 0, isatty(peer), !strcmp(ttyname(peer), name));
	struct termio { unsigned short i, o, c, l; unsigned char line, cc[8]; } old;
	int got = ioctl(os, 0x5405, &old);
	printf("TCGETA %s erase %d\n", err(got), old.cc[2]);
	close(peer);
	close(os); close(om);
	printf("gone after master: %d\n", open(name, O_RDWR | O_NOCTTY) < 0 && errno == ENOENT);
	return 0;
}
