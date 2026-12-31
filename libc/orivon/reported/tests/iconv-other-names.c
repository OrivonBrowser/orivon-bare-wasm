// The other names glibc knows a character set by ("850", "IBM850", "L1"): each opens, and reads two bytes as its own set does.
#include <errno.h>
#include <iconv.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

static const struct { const char *name; int legacy; } names[] = {
	{"ISO-IR-100", 1}, {"ISO_8859-1:1987", 1}, {"L1", 1}, {"IBM819", 1}, {"CP819", 1}, {"CSISOLATIN1", 1}, {"8859_1", 1}, {"OSF00010001", 1},
	{"ISO-IR-203", 1}, {"ISO_8859-15:1998", 1}, {"MS-ANSI", 1}, {"CSUNICODE", 0}, {"ISO-IR-101", 1}, {"ISO_8859-2:1987", 1}, {"LATIN2", 1}, {"L2", 1},
	{"CSISOLATIN2", 1}, {"8859_2", 1}, {"OSF00010002", 1}, {"IBM912", 1}, {"CP912", 1}, {"ISO-IR-109", 1}, {"ISO_8859-3:1988", 1}, {"LATIN3", 1},
	{"L3", 1}, {"CSISOLATIN3", 1}, {"8859_3", 1}, {"OSF00010003", 1}, {"ISO-IR-110", 1}, {"ISO_8859-4:1988", 1}, {"LATIN4", 1}, {"L4", 1},
	{"CSISOLATIN4", 1}, {"8859_4", 1}, {"OSF00010004", 1}, {"ISO-IR-144", 1}, {"ISO_8859-5:1988", 1}, {"CYRILLIC", 1}, {"CSISOLATINCYRILLIC", 1},
	{"8859_5", 1}, {"OSF00010005", 1}, {"IBM915", 1}, {"CP915", 1}, {"ISO-IR-127", 1}, {"ISO_8859-6:1987", 1}, {"ECMA-114", 1}, {"ASMO-708", 1},
	{"ARABIC", 1}, {"CSISOLATINARABIC", 1}, {"8859_6", 1}, {"OSF00010006", 1}, {"IBM1089", 1}, {"CP1089", 1}, {"ISO-IR-126", 1}, {"ISO_8859-7:2003", 1},
	{"ISO_8859-7:1987", 1}, {"ELOT_928", 1}, {"ECMA-118", 1}, {"GREEK", 1}, {"GREEK8", 1}, {"CSISOLATINGREEK", 1}, {"8859_7", 1}, {"OSF00010007", 1},
	{"IBM813", 1}, {"CP813", 1}, {"ISO-IR-138", 1}, {"ISO_8859-8:1988", 1}, {"HEBREW", 1}, {"CSISOLATINHEBREW", 1}, {"8859_8", 1}, {"OSF00010008", 1},
	{"IBM916", 1}, {"CP916", 1}, {"ISO-IR-148", 1}, {"ISO_8859-9:1989", 1}, {"LATIN5", 1}, {"L5", 1}, {"CSISOLATIN5", 1}, {"8859_9", 1},
	{"OSF00010009", 1}, {"IBM920", 1}, {"CP920", 1}, {"TS-5881", 1}, {"ECMA-128", 1}, {"ISO-IR-157", 1}, {"ISO_8859-10:1992", 1}, {"LATIN6", 1},
	{"L6", 1}, {"CSISOLATIN6", 1}, {"OSF0001000A", 1}, {"ISO-IR-179", 1}, {"LATIN7", 1}, {"L7", 1}, {"BALTIC", 1}, {"ISO-IR-199", 1}, {"LATIN8", 1},
	{"L8", 1}, {"ISO_8859-14:1998", 1}, {"ISO-CELTIC", 1}, {"ISO-IR-226", 1}, {"LATIN10", 1}, {"L10", 1}, {"ISO_8859-16:2001", 1}, {"MS_KANJI", 1},
	{"CSSHIFTJIS", 1}, {"CSKOI8R", 1}, {"437", 1}, {"CSPC8CODEPAGE437", 1}, {"OSF100201B5", 1}, {"IBM437", 1}, {"850", 1}, {"CSPC850MULTILINGUAL", 1},
	{"OSF10020352", 1}, {"IBM850", 1}, {"866", 1}, {"CSIBM866", 1}, {"IBM866", 1}, {"1047", 1}, {"OSF10020417", 1}, {"CSEUCKR", 1}, {"OSF0004000a", 1},
	{"MSCP949", 1}, {"OSF100203B5", 1}, {"UHC", 1}, {"CN-BIG5", 1}, {"CSEUCPKDFMTJAPANESE", 1}, {"OSF00030010", 1}, {"UJIS", 1}, {"EUCCN", 1},
	{"csGB2312", 1}, {"CN-GB", 1}, {"GB13000", 1}, {"MS936", 1}, {"WINDOWS-936", 1}, {"MS-EE", 1}, {"MS-CYRL", 1}, {"MS-GREEK", 1}, {"MS-TURK", 1},
	{"MS-HEBR", 1}, {"MS-ARAB", 1}, {"WINBALTRIM", 1}, {"CSISO2022JP", 0}, {"TIS620-0", 1}, {"TIS620.2529-1", 1}, {"TIS620.2533-0", 1}, {"ISO-IR-166", 1},
	{"ISO-IR-193", 0}, {"OSF05010001", 0}, {"ISO-10646/UTF-8", 0}, {"CSUCS4", 0}, {"ISO-10646", 0}, {"10646-1:1993", 0}, {"10646-1:1993/UCS4", 0},
	{"OSF00010104", 0}, {"OSF00010105", 0}, {"OSF00010106", 0}, {"OSF00010100", 0}, {"OSF00010101", 0}, {"OSF00010102", 0}, {"UNICODELITTLE", 0},
	{"ANSI_X3.4", 0}, {"ISO-IR-6", 0}, {"ANSI_X3.4-1986", 0}, {"ISO_646.IRV:1991", 0}, {"US", 0}, {"IBM367", 0}, {"CP367", 0}, {"CSASCII", 0},
	{"OSF00010020", 0}, {"UNICODEBIG", 0},
};

static void convert(const char *name)
{
	iconv_t cd = iconv_open("UTF-8", name);
	printf("%s:", name);
	if (cd == (iconv_t)-1) { printf(" refused %s\n", strerror(errno)); return; }
	char in[] = "\xb1\xe1", out[32], *from = in, *to = out;
	size_t have = 2, room = sizeof out;
	size_t r = iconv(cd, &from, &have, &to, &room);
	/* glibc holds back a letter that a mark may still follow. */
	iconv(cd, NULL, NULL, &to, &room);
	for (char *p = out; p < to; p++) printf(" %02x", (unsigned char)*p);
	printf(" (%zd, %zu left)\n", (ssize_t)r, have);
	iconv_close(cd);
}

int main(void)
{
	for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
		if (names[i].legacy) { convert(names[i].name); continue; }
		iconv_t cd = iconv_open(names[i].name, "UTF-8"), back = iconv_open("UTF-8", names[i].name);
		printf("%s: %s %s\n", names[i].name, cd == (iconv_t)-1 ? "refused" : "opened", back == (iconv_t)-1 ? "refused" : "opened");
		if (cd != (iconv_t)-1) iconv_close(cd);
		if (back != (iconv_t)-1) iconv_close(back);
	}
	const char *spelled[] = {"l1", "Ibm850", "850//TRANSLIT", "L1//IGNORE", "L11", "85", "8500", "IBM", "L", "//", "//TRANSLIT"};
	for (size_t i = 0; i < sizeof spelled / sizeof *spelled; i++) {
		errno = 0;
		iconv_t cd = iconv_open(spelled[i], "UTF-8");
		printf("%s: %s %s\n", spelled[i], cd == (iconv_t)-1 ? "refused" : "opened", errno == EINVAL ? "EINVAL" : "");
		if (cd != (iconv_t)-1) iconv_close(cd);
	}
	return 0;
}
