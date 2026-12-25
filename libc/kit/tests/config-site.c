// What each check of share/config.site would find if a configure could run its test program: one line "name=answer" each.
// prove.sh runs it on the host, in the build with fork, and it must print what share/config.site says.
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <netdb.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/select.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void say(const char *name, const char *answer) { printf("%s=%s\n", name, answer); fflush(stdout); }
static void yes(const char *name, int ok) { say(name, ok ? "yes" : "no"); }

static volatile sig_atomic_t seen;
static void count(int signal_number) { (void)signal_number; seen++; }

static int format(char *to, size_t size, const char *shape, ...) {
	va_list args;
	va_start(args, shape);
	int length = vsnprintf(to, size, shape, args);
	va_end(args);
	return length;
}

/* Which way the stack grows, as autoconf asks it. */
static __attribute__((noinline)) int stack_direction(volatile char *outer) {
	volatile char inner = 0;
	return &inner < outer ? -1 : 1;
}

static int child_status(int use_vfork, int code) {
	int status = -1;
	pid_t child = use_vfork ? vfork() : fork();
	if (child == 0) _exit(code);
	if (child < 0 || waitpid(child, &status, 0) != child) return -1;
	return status;
}

#include "config-site-servers.h"

int main(void) {
	char text[64];
	char *cwd = getcwd(NULL, 0);
	yes("bash_cv_getcwd_malloc", cwd && cwd[0] == '/');
	free(cwd);

	sigjmp_buf back;
	int jumped = sigsetjmp(back, 1);
	if (!jumped) siglongjmp(back, 2);
	say("bash_cv_func_sigsetjmp", jumped == 2 ? "present" : "missing");

	unlink("pipe.test");
	say("bash_cv_sys_named_pipes", mkfifo("pipe.test", 0600) == 0 ? "present" : "missing");
	unlink("pipe.test");

	struct sigaction action = {.sa_handler = count};
	seen = 0;
	int real_time = sigaction(SIGRTMIN, &action, NULL) == 0 && raise(SIGRTMIN) == 0 && seen == 1;
	yes("bash_cv_unusable_rtsigs", !real_time);

	signal(SIGUSR1, count);
	seen = 0;
	raise(SIGUSR1);
	raise(SIGUSR1);
	yes("bash_cv_must_reinstall_sighandlers", seen != 2);

	setlocale(LC_ALL, "C");
	int collates = strcoll("a", "b") < 0 && strcoll("b", "a") > 0 && strcoll("A", "a") < 0 && strcoll("ab", "ab") == 0;
	yes("bash_cv_func_strcoll_broken", !collates);
	yes("ac_cv_func_strcoll_works", collates);

	int length = snprintf(NULL, 0, "%d", 12345), cut = snprintf(text, 3, "%d", 12345);
	yes("bash_cv_func_snprintf", length == 5 && cut == 5 && strcmp(text, "12") == 0);
	length = format(NULL, 0, "%s", "four"), cut = format(text, 3, "%s", "four");
	yes("bash_cv_func_vsnprintf", length == 4 && cut == 4 && strcmp(text, "fo") == 0);
	yes("hw_cv_func_snprintf_c99", snprintf(text, 0, "%d", 12345) == 5 && snprintf(NULL, 0, "%s", "four") == 4);
	yes("hw_cv_func_vsnprintf_c99", format(NULL, 0, "%s", "four") == 4);
	{ void *here = &length, *back = NULL; snprintf(text, sizeof text, "%p", here);
	  yes("cvs_cv_func_printf_ptr", sscanf(text, "%p", &back) == 1 && back == here); }
	snprintf(text, sizeof text, "%a", 1.0);
	yes("bash_cv_printf_a_format", strncmp(text, "0x1", 3) == 0);

	{ struct timeval tick = { 0, 1000 }; yes("ccvs_cv_func_select_hang", select(0, NULL, NULL, NULL, &tick) != 0); }

	{ volatile char here = 0; int way = stack_direction(&here); printf("ac_cv_c_stack_direction=%d\nsv_cv_stack_direction=%d\n", way, way);
	  printf("sv_cv_stack_direction_msg=grows %s\n", way < 0 ? "down" : "up"); }

	int status = child_status(0, 7);
	printf("bash_cv_wexitstatus_offset=%d\n", (status >> 8) == 7 ? 8 : (status & 0xff) == 7 ? 0 : -1);
	yes("ac_cv_func_fork_works", status >= 0 && WEXITSTATUS(status) == 7);
	status = child_status(1, 9);
	yes("ac_cv_func_vfork_works", status >= 0 && WEXITSTATUS(status) == 9);
	int ignored;
	errno = 0;
	pid_t none = waitpid(-1, &ignored, WNOHANG | WCONTINUED);
	yes("bash_cv_wcontinued_broken", !(none == -1 && errno == ECHILD));

	int file = open("file.test", O_CREAT | O_WRONLY | O_TRUNC, 0600);
	DIR *folder = opendir("file.test");
	yes("bash_cv_opendir_not_robust", folder != NULL);
	struct stat before, after;
	fstat(file, &before);
	yes("ac_cv_func_chown_works", chown("file.test", (uid_t)-1, (gid_t)-1) == 0 && stat("file.test", &after) == 0 &&
		after.st_uid == before.st_uid && after.st_gid == before.st_gid);
	close(file);
	yes("ac_cv_func_stat_empty_string_bug", stat("", &after) == 0);
	yes("ac_cv_func_lstat_empty_string_bug", lstat("", &after) == 0);

	int mktime_right = 1;
	const time_t times[] = {0, 1, 86399, 951827696, 2147483000, (time_t)4102444800};
	for (unsigned i = 0; i < sizeof times / sizeof *times; i++) {
		struct tm broken = *localtime(&times[i]);
		if (mktime(&broken) != times[i]) mktime_right = 0;
	}
	yes("ac_cv_func_working_mktime", mktime_right);

	yes("gl_cv_func_strchrnul_works", *strchrnul("abc", 'z') == 0 && *strchrnul("abc", 'b') == 'b');
	yes("gl_cv_func_strcasecmp_works", strcasecmp("abc", "ABC") == 0 && strcasecmp("a", "B") < 0 && strncasecmp("ab", "AC", 1) == 0);
	yes("ac_cv_func_memcmp_working", memcmp("\200", "\001", 1) > 0 && memcmp("x\0a", "x\0b", 3) < 0);
	const char *hay = "abc";
	say("tcl_cv_strstr_unbroken", strstr("\0abc", "abc") == NULL && strstr(hay, "c") == hay + 2 ? "ok" : "broken");
	char *end;
	const char *zero = "0";
	say("tcl_cv_strtoul_unbroken", strtoul(zero, &end, 10) == 0 && end == zero + 1 ? "ok" : "broken");

	say("zsh_cv_64_bit_type", sizeof(long long) == 8 && sizeof(long) != 8 ? "long long" : "long");
	say("zsh_cv_64_bit_utype", sizeof(long long) == 8 && sizeof(long) != 8 ? "unsigned long long" : "unsigned long");
	yes("zsh_cv_off_t_is_64_bit", sizeof(off_t) == 8);
	yes("zsh_cv_ino_t_is_64_bit", sizeof(ino_t) == 8);
	snprintf(text, sizeof text, "%lld", 9000000000LL);
	yes("zsh_cv_printf_has_lld", strcmp(text, "9000000000") == 0);

	void *first = malloc(0);
	yes("ac_cv_func_malloc_0_nonnull", first != NULL);
	void *grown = realloc(NULL, 0);
	yes("ac_cv_func_realloc_0_nonnull", grown != NULL);
	free(first);
	free(grown);
	long page = sysconf(_SC_PAGESIZE);
	char *map = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	char *fixed = map == MAP_FAILED ? MAP_FAILED : mmap(map + page, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	yes("ac_cv_func_mmap_fixed_mapped", fixed != MAP_FAILED && fixed == map + page);

	yes("ac_cv_func_getpgrp_void", getpgrp() == getpgid(0));
	gid_t groups[64];
	yes("ac_cv_func_getgroups_works", getgroups(0, NULL) >= 0 && getgroups(64, groups) >= 0);

	yes("ac_cv_file__dev_ptmx", access("/dev/ptmx", F_OK) == 0);
	yes("ac_cv_file__dev_ptc", access("/dev/ptc", F_OK) == 0);
	yes("ac_cv_file__dev_urandom", access("/dev/urandom", F_OK) == 0);
	yes("ac_cv_file__dev_zero", access("/dev/zero", F_OK) == 0);
	struct addrinfo hints = {.ai_flags = AI_PASSIVE, .ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM}, *found = NULL;
	yes("ac_cv_buggy_getaddrinfo", getaddrinfo(NULL, "0", &hints, &found) != 0);
	unlink("file.test");
	servers();
	return 0;
}
