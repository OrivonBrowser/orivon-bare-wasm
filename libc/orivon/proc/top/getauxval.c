// The values a Linux kernel hands a program as it starts it. A WebAssembly program has no vector of them on its stack,
// so each is worked out when it is asked for; what names a part of an ELF file is not there.
#include <elf.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <sys/auxv.h>
#include <sys/random.h>
#include <unistd.h>

static unsigned char seed[16];
static char executable[PATH_MAX];

static unsigned long random_bytes(void)
{
	static int made;
	if (!made) {
		getentropy(seed, sizeof seed);
		made = 1;
	}
	return (unsigned long)seed;
}

static unsigned long executable_name(void)
{
	if (!executable[0]) {
		int saved = errno;
		ssize_t n = readlink("/proc/self/exe", executable, sizeof executable - 1);
		executable[n > 0 ? n : 0] = 0;
		errno = saved;
	}
	return executable[0] ? (unsigned long)executable : 0;
}

unsigned long getauxval(unsigned long item)
{
	switch (item) {
	case AT_PAGESZ: return sysconf(_SC_PAGESIZE);
	case AT_CLKTCK: return 100;
	case AT_UID: return getuid();
	case AT_EUID: return geteuid();
	case AT_GID: return getgid();
	case AT_EGID: return getegid();
	case AT_SECURE:
	case AT_HWCAP:
	case AT_HWCAP2: return 0;
	case AT_PLATFORM: return (unsigned long)"wasm32";
	case AT_RANDOM: return random_bytes();
	case AT_EXECFN: {
		unsigned long name = executable_name();
		if (name) return name;
		break;
	}
	}
	errno = ENOENT;
	return 0;
}
