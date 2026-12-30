// The names glibc gives errors and signals: strerrorname_np, sigabbrev_np and their kin, and two old toys.
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <locale.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define E(name) case name: return #name;

const char *strerrorname_np(int error)
{
	switch (error) {
	case 0: return "0";
	E(EPERM) E(ENOENT) E(ESRCH) E(EINTR) E(EIO) E(ENXIO) E(E2BIG) E(ENOEXEC) E(EBADF) E(ECHILD) E(EAGAIN) E(ENOMEM)
	E(EACCES) E(EFAULT) E(ENOTBLK) E(EBUSY) E(EEXIST) E(EXDEV) E(ENODEV) E(ENOTDIR) E(EISDIR) E(EINVAL) E(ENFILE)
	E(EMFILE) E(ENOTTY) E(ETXTBSY) E(EFBIG) E(ENOSPC) E(ESPIPE) E(EROFS) E(EMLINK) E(EPIPE) E(EDOM) E(ERANGE)
	E(EDEADLK) E(ENAMETOOLONG) E(ENOLCK) E(ENOSYS) E(ENOTEMPTY) E(ELOOP) E(ENOMSG) E(EIDRM) E(ECHRNG) E(EL2NSYNC)
	E(EL3HLT) E(EL3RST) E(ELNRNG) E(EUNATCH) E(ENOCSI) E(EL2HLT) E(EBADE) E(EBADR) E(EXFULL) E(ENOANO) E(EBADRQC)
	E(EBADSLT) E(EBFONT) E(ENOSTR) E(ENODATA) E(ETIME) E(ENOSR) E(ENONET) E(ENOPKG) E(EREMOTE) E(ENOLINK) E(EADV)
	E(ESRMNT) E(ECOMM) E(EPROTO) E(EMULTIHOP) E(EDOTDOT) E(EBADMSG) E(EOVERFLOW) E(ENOTUNIQ) E(EBADFD) E(EREMCHG)
	E(ELIBACC) E(ELIBBAD) E(ELIBSCN) E(ELIBMAX) E(ELIBEXEC) E(EILSEQ) E(ERESTART) E(ESTRPIPE) E(EUSERS) E(ENOTSOCK)
	E(EDESTADDRREQ) E(EMSGSIZE) E(EPROTOTYPE) E(ENOPROTOOPT) E(EPROTONOSUPPORT) E(ESOCKTNOSUPPORT)
	E(EPFNOSUPPORT) E(EAFNOSUPPORT) E(EADDRINUSE) E(EADDRNOTAVAIL) E(ENETDOWN) E(ENETUNREACH) E(ENETRESET)
	E(ECONNABORTED) E(ECONNRESET) E(ENOBUFS) E(EISCONN) E(ENOTCONN) E(ESHUTDOWN) E(ETOOMANYREFS) E(ETIMEDOUT)
	E(ECONNREFUSED) E(EHOSTDOWN) E(EHOSTUNREACH) E(EALREADY) E(EINPROGRESS) E(ESTALE) E(EUCLEAN) E(ENOTNAM)
	E(ENAVAIL) E(EISNAM) E(EREMOTEIO) E(EDQUOT) E(ENOMEDIUM) E(EMEDIUMTYPE) E(ECANCELED) E(ENOKEY) E(EKEYEXPIRED)
	E(EKEYREVOKED) E(EKEYREJECTED) E(EOWNERDEAD) E(ENOTRECOVERABLE) E(ERFKILL) E(EHWPOISON)
	E(EOPNOTSUPP)
#if ENOTSUP != EOPNOTSUPP
	E(ENOTSUP)
#endif
	}
	return 0;
}

// Where the number has a name the text is its own, not the one for an unknown error.
const char *strerrordesc_np(int error)
{
	return strerrorname_np(error) ? strerror_l(error, newlocale(LC_ALL_MASK, "C", 0)) : 0;
}

#undef E
#define E(name) case SIG##name: return #name;

const char *sigabbrev_np(int sig)
{
	switch (sig) {
	E(HUP) E(INT) E(QUIT) E(ILL) E(TRAP) E(ABRT) E(BUS) E(FPE) E(KILL) E(USR1) E(SEGV) E(USR2) E(PIPE) E(ALRM) E(TERM)
	E(STKFLT) E(CHLD) E(CONT) E(STOP) E(TSTP) E(TTIN) E(TTOU) E(URG) E(XCPU) E(XFSZ) E(VTALRM) E(PROF) E(WINCH)
	E(POLL) E(PWR) E(SYS)
	}
	return 0;
}

const char *sigdescr_np(int sig)
{
	return sigabbrev_np(sig) ? strsignal(sig) : 0;
}

void *memfrob(void *memory, size_t size)
{
	unsigned char *p = memory;
	while (size--) *p++ ^= 42;
	return memory;
}

char *strfry(char *text)
{
	for (size_t left = strlen(text); left > 1; left--) {
		size_t other = arc4random_uniform(left);
		char kept = text[left - 1];
		text[left - 1] = text[other];
		text[other] = kept;
	}
	return text;
}

_Noreturn void __assert_perror_fail(int error, const char *file, int line, const char *function)
{
	fprintf(stderr, "%s: %s:%d: %s: Unexpected error: %s.\n", program_invocation_short_name, file, line, function, strerror(error));
	abort();
}
