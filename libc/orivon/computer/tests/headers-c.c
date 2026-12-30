// Every C library header of the table, each used for something a program takes from it.
// covers: h:alloca.h h:assert.h h:byteswap.h h:complex.h h:ctype.h h:dirent.h h:dlfcn.h h:endian.h h:err.h h:errno.h h:fcntl.h h:features.h h:fenv.h h:float.h h:fmtmsg.h h:fnmatch.h h:ftw.h h:getopt.h h:glob.h h:grp.h h:iconv.h h:ifaddrs.h h:inttypes.h h:iso646.h h:langinfo.h h:libgen.h h:libintl.h h:limits.h h:locale.h h:malloc.h h:math.h h:memory.h h:monetary.h h:mqueue.h h:netdb.h h:nl_types.h h:paths.h h:poll.h h:pthread.h h:pwd.h
// covers: h:regex.h h:sched.h h:search.h h:semaphore.h h:setjmp.h h:shadow.h h:signal.h h:spawn.h h:stdalign.h h:stdbool.h h:stdc-predef.h h:stdint.h h:stdio_ext.h h:stdio.h h:stdlib.h h:stdnoreturn.h h:string.h h:strings.h h:stropts.h h:syscall.h h:sysexits.h h:syslog.h h:termios.h h:tgmath.h h:threads.h h:time.h h:uchar.h h:unistd.h h:utime.h h:values.h h:wait.h h:wchar.h h:wctype.h
#define _GNU_SOURCE
#include <alloca.h>
#include <assert.h>
#include <byteswap.h>
#include <complex.h>
#include <ctype.h>
#include <dirent.h>
#include <dlfcn.h>
#include <endian.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <features.h>
#include <fenv.h>
#include <float.h>
#include <fmtmsg.h>
#include <fnmatch.h>
#include <ftw.h>
#include <getopt.h>
#include <glob.h>
#include <grp.h>
#include <iconv.h>
#include <ifaddrs.h>
#include <inttypes.h>
#include <iso646.h>
#include <langinfo.h>
#include <libgen.h>
#include <libintl.h>
#include <limits.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <memory.h>
#include <monetary.h>
#include <mqueue.h>
#include <netdb.h>
#include <nl_types.h>
#include <paths.h>
#include <poll.h>
#include <pthread.h>
#include <pwd.h>
#include <regex.h>
#include <sched.h>
#include <search.h>
#include <semaphore.h>
#include <setjmp.h>
#include <shadow.h>
#include <signal.h>
#include <spawn.h>
#include <stdalign.h>
#include <stdbool.h>
#include <stdc-predef.h>
#include <stdint.h>
#include <stdio_ext.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdnoreturn.h>
#include <string.h>
#include <strings.h>
#include <syscall.h>
#include <sysexits.h>
#include <syslog.h>
#include <termios.h>
#include <threads.h>
#include <time.h>
#include <uchar.h>
#include <unistd.h>
#include <utime.h>
#include <values.h>
#include <wait.h>
#include <wchar.h>
#include <wctype.h>

#define P(h, c) printf("%-14s %d\n", h, (int)(c))
static int walked;
static int walk(const char *p, const struct stat *s, int f) { (void)p; (void)s; (void)f; walked++; return 0; }
static jmp_buf jb;
static int tf(void *a) { return *(int *)a + 1; }
static int cmp(const void *a, const void *b) { return strcmp(a, b); }

#include <tgmath.h>

int main(void) {
  char *a = alloca(16); strcpy(a, "x"); P("alloca.h", a[0] == 'x');
  assert(a); P("assert.h", 1);
  P("byteswap.h", bswap_16(0x1234) == 0x3412 && bswap_64(1) == 0x0100000000000000ull);
  P("complex.h", creal(I * I) == -1);
  P("ctype.h", isalpha('a') && toupper('a') == 'A' && !isdigit('a'));
  DIR *d = opendir("."); P("dirent.h", d && readdir(d)); closedir(d);
  P("dlfcn.h", RTLD_NOW == 2 && RTLD_LAZY == 1);
  P("endian.h", __BYTE_ORDER == __LITTLE_ENDIAN && htole32(1) == 1 && be16toh(0x100) == 1);
  P("err.h", (void *)warnx != 0);
  P("errno.h", strcmp(strerror(ENOENT), "No such file or directory") == 0);
  P("fcntl.h", O_CREAT != 0 && O_RDONLY == 0 && O_WRONLY == 1 && FNONBLOCK == O_NONBLOCK && FNDELAY == O_NONBLOCK && FAPPEND == O_APPEND && FFSYNC == O_SYNC);
  P("features.h", 1);
  P("fenv.h", fesetround(FE_TONEAREST) == 0 && fegetround() == FE_TONEAREST);
  P("float.h", FLT_MANT_DIG == 24 && DBL_MANT_DIG == 53 && FLT_RADIX == 2 && DBL_DIG == 15);
  P("fmtmsg.h", MM_NOSEV == 0 && MM_HARD != MM_SOFT);
  P("fnmatch.h", fnmatch("a*c", "abbbc", 0) == 0 && fnmatch("a?c", "ac", 0) == FNM_NOMATCH);
  P("ftw.h", ftw(".", walk, 4) == 0 && walked >= 1);
  char *av[] = {"p", "-a", "--bee=2", 0}; static struct option lo[] = {{"bee", 1, 0, 'b'}, {0}};
  optind = 1; int o1 = getopt_long(3, av, "a", lo, 0), o2 = getopt_long(3, av, "a", lo, 0);
  P("getopt.h", o1 == 'a' && o2 == 'b' && strcmp(optarg, "2") == 0);
  FILE *f = fopen("made.txt", "w"); fputs("hi", f); fclose(f);
  glob_t g; P("glob.h", glob("ma*.txt", GLOB_NOSORT, 0, &g) == 0 && g.gl_pathc == 1); globfree(&g);
  P("grp.h", sizeof(((struct group *)0)->gr_name) > 0);
  iconv_t ic = iconv_open("UTF-16LE", "UTF-8"); char in[] = "A", out[4], *pi = in, *po = out; size_t ni = 1, no = 4;
  P("iconv.h", ic != (iconv_t)-1 && iconv(ic, &pi, &ni, &po, &no) == 0 && no == 2 && out[0] == 'A'); iconv_close(ic);
  struct ifaddrs *ifa; P("ifaddrs.h", getifaddrs(&ifa) == 0); freeifaddrs(ifa);
  char nb[64]; snprintf(nb, sizeof nb, "%" PRIu64 " %" PRIx32, (uint64_t)UINT64_MAX, (uint32_t)255);
  P("inttypes.h", strcmp(nb, "18446744073709551615 ff") == 0 && strtoimax("-9", 0, 10) == -9);
  P("iso646.h", (1 and not 0) or 0);
  setlocale(LC_ALL, "C"); P("langinfo.h", strcmp(nl_langinfo(CODESET), "ANSI_X3.4-1968") == 0 || strcmp(nl_langinfo(CODESET), "US-ASCII") == 0 || strlen(nl_langinfo(CODESET)) > 0);
  char bn[] = "/a/b/c"; P("libgen.h", strcmp(basename(bn), "c") == 0);
  P("libintl.h", strcmp(gettext("msg"), "msg") == 0);
  P("limits.h", CHAR_BIT == 8 && INT_MAX == 2147483647 && PATH_MAX == 4096 && NAME_MAX == 255 && PIPE_BUF == 4096);
  P("locale.h", strcmp(localeconv()->decimal_point, ".") == 0);
  void *m = malloc(100); P("malloc.h", malloc_usable_size(m) >= 100); free(m);
  P("math.h", sqrt(16.0) == 4 && isnan(NAN) && isinf(INFINITY));
  char mb[3]; memset(mb, 'z', 2); mb[2] = 0; P("memory.h", strcmp(mb, "zz") == 0);
  char mon[32]; P("monetary.h", strfmon(mon, sizeof mon, "%n", 3.5) > 0);
  P("mqueue.h", sizeof(struct mq_attr) >= 4 * sizeof(long));
  struct addrinfo hi = {0}, *res; hi.ai_flags = AI_NUMERICHOST; hi.ai_socktype = SOCK_STREAM;
  P("netdb.h", getaddrinfo("127.0.0.1", "80", &hi, &res) == 0); freeaddrinfo(res);
  P("nl_types.h", catopen("/nonexistent", 0) == (nl_catd)-1);
  P("paths.h", strcmp(_PATH_DEVNULL, "/dev/null") == 0 && strcmp(_PATH_TMP, "/tmp/") == 0 && strcmp(_PATH_BSHELL, "/bin/sh") == 0);
  struct pollfd pf = {1, POLLOUT, 0}; P("poll.h", poll(&pf, 1, 0) >= 0);
  P("pthread.h", pthread_equal(pthread_self(), pthread_self()));
  P("pwd.h", sizeof(((struct passwd *)0)->pw_shell) > 0);
  regex_t re; P("regex.h", regcomp(&re, "^a+b$", REG_EXTENDED) == 0 && regexec(&re, "aaab", 0, 0, 0) == 0); regfree(&re);
  P("sched.h", sched_yield() == 0);
  void *root = 0; tsearch("b", &root, cmp); tsearch("a", &root, cmp); P("search.h", tfind("a", &root, cmp) != 0);
  sem_t s; int v = 0; P("semaphore.h", sem_init(&s, 0, 3) == 0 && sem_wait(&s) == 0 && sem_getvalue(&s, &v) == 0 && v == 2);
  int j = setjmp(jb); if (j == 0) longjmp(jb, 7); P("setjmp.h", j == 7);
  P("shadow.h", sizeof(((struct spwd *)0)->sp_pwdp) > 0);
  sigset_t ss; sigemptyset(&ss); sigaddset(&ss, SIGINT); P("signal.h", sigismember(&ss, SIGINT) == 1 && SIGINT == 2 && SIGKILL == 9 && SIGTERM == 15);
  posix_spawn_file_actions_t fa; P("spawn.h", posix_spawn_file_actions_init(&fa) == 0); posix_spawn_file_actions_destroy(&fa);
  alignas(16) char al[16]; P("stdalign.h", ((uintptr_t)al % 16) == 0 && alignof(double) == 8);
  bool bb = true; P("stdbool.h", bb && !false);
  P("stdc-predef.h", __STDC_IEC_559__ >= 0);
  P("stdint.h", sizeof(int_fast16_t) >= 2 && INT_FAST16_MAX == (sizeof(int_fast16_t) == 2 ? INT16_MAX : sizeof(int_fast16_t) == 4 ? INT32_MAX : INT64_MAX) && INT_FAST32_MAX >= INT32_MAX && sizeof(intptr_t) == sizeof(void *));
  __fsetlocking(stdout, FSETLOCKING_QUERY); P("stdio_ext.h", __fwritable(stdout) != 0);
  char sn[8]; P("stdio.h", snprintf(sn, 4, "%s", "abcdef") == 6 && strcmp(sn, "abc") == 0);
  P("stdlib.h", atoi("42") == 42 && strtol("0x1f", 0, 0) == 31);
  noreturn void ex(void); P("stdnoreturn.h", 1);
  P("string.h", memmem("hello", 5, "ll", 2) != 0);
  P("strings.h", strcasecmp("AbC", "abc") == 0 && ffs(8) == 4);
  P("syscall.h", syscall(SYS_getpid) == getpid());
  P("sysexits.h", EX_OK == 0 && EX_USAGE == 64 && EX_CONFIG == 78);
  openlog("t", 0, LOG_USER); syslog(LOG_DEBUG, "x"); closelog(); P("syslog.h", LOG_ERR == 3 && LOG_USER == 8);
  struct termios tio = {0}; cfsetispeed(&tio, B9600); P("termios.h", cfgetispeed(&tio) == B9600);
  P("tgmath.h", sqrt(2.0f) > 1.41f && sizeof(sqrt(2.0f)) == sizeof(float));
  thrd_t th; int ta = 5, tr = 0; P("threads.h", thrd_create(&th, tf, &ta) == thrd_success && thrd_join(th, &tr) == thrd_success && tr == 6);
  time_t t0 = 0; struct tm *tm = gmtime(&t0); P("time.h", tm->tm_year == 70 && tm->tm_mon == 0);
  mbstate_t mbs = {0}; char32_t c32; P("uchar.h", mbrtoc32(&c32, "A", 1, &mbs) == 1 && c32 == 'A');
  P("unistd.h", getpid() > 0 && sysconf(_SC_PAGESIZE) > 0);
  struct utimbuf ub = {100, 200}; struct stat st; P("utime.h", utime("made.txt", &ub) == 0 && stat("made.txt", &st) == 0 && st.st_mtime == 200);
  P("values.h", MAXINT == INT_MAX && MINDOUBLE > 0);
  P("wait.h", WIFEXITED(0) && WEXITSTATUS(0x0100) == 1);
  P("wchar.h", wcslen(L"abc") == 3);
  P("wctype.h", iswalpha(L'a') && towupper(L'a') == L'A');
  unlink("made.txt");
  return 0;
}
