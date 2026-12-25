// The tables of mounted file systems (fstab, mtab), with a blank or a backslash in a field written as its octal escape.
#include <mntent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_BYTES 4096

FILE *setmntent(const char *name, const char *mode)
{
	return fopen(name, mode);
}

int endmntent(FILE *f)
{
	if (f) fclose(f);
	return 1;
}

static int octal(char c)
{
	return c >= '0' && c <= '7';
}

static void unescape(char *s)
{
	char *out = s;
	while (*s) {
		if (s[0] == '\\' && octal(s[1]) && octal(s[2]) && octal(s[3])) {
			*out++ = (s[1] - '0') << 6 | (s[2] - '0') << 3 | (s[3] - '0');
			s += 4;
		} else if (s[0] == '\\' && s[1] == '\\') *out++ = '\\', s += 2;
		else *out++ = *s++;
	}
	*out = 0;
}

struct mntent *getmntent_r(FILE *f, struct mntent *out, char *line, int size)
{
	for (;;) {
		if (!fgets(line, size, f)) return 0;
		size_t length = strlen(line);
		if (length && line[length - 1] != '\n') {
			// A line longer than the buffer: what fits is read, the rest dropped.
			int c;
			while ((c = getc(f)) != EOF && c != '\n');
		}
		char *save, *name = strtok_r(line, " \t\n", &save);
		if (!name || *name == '#') continue;
		char *field[3];
		for (int i = 0; i < 3; i++) {
			field[i] = strtok_r(0, " \t\n", &save);
			if (!field[i]) field[i] = "";
			else unescape(field[i]);
		}
		unescape(name);
		char *freq = strtok_r(0, " \t\n", &save), *pass = freq ? strtok_r(0, " \t\n", &save) : 0;
		*out = (struct mntent){ name, field[0], field[1], field[2], freq ? atoi(freq) : 0, pass ? atoi(pass) : 0 };
		return out;
	}
}

struct mntent *getmntent(FILE *f)
{
	static struct mntent one;
	static char line[LINE_BYTES];
	return getmntent_r(f, &one, line, sizeof line);
}

static void escaped(FILE *f, const char *s)
{
	for (; *s; s++)
		if (strchr(" \t\n\\", *s)) fprintf(f, "\\%03o", (unsigned char)*s);
		else putc(*s, f);
	putc(' ', f);
}

int addmntent(FILE *f, const struct mntent *m)
{
	if (fseek(f, 0, SEEK_END)) return 1;
	escaped(f, m->mnt_fsname);
	escaped(f, m->mnt_dir);
	escaped(f, m->mnt_type);
	escaped(f, m->mnt_opts);
	fprintf(f, "%d %d\n", m->mnt_freq, m->mnt_passno);
	return ferror(f) || fflush(f) ? 1 : 0;
}

char *hasmntopt(const struct mntent *m, const char *option)
{
	size_t length = strlen(option);
	for (char *p = m->mnt_opts; p; p = strchr(p, ',')) {
		if (*p == ',') p++;
		if (!strncmp(p, option, length) && (!p[length] || p[length] == ',' || p[length] == '=')) return p;
	}
	return 0;
}
