// covers: f:get_avphys_pages f:get_nprocs f:get_nprocs_conf f:get_phys_pages f:getauxval f:getegid f:gethostname f:getloadavg f:getuid f:sysconf
// covers: f:sysinfo f:uname
#include <elf.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <unistd.h>

#define SAY(x) printf("%s: %s\n", #x, (x) ? "yes" : "no")

int main(void)
{
	struct utsname u;
	SAY(uname(&u) == 0);
	printf("sysname %s\n", u.sysname);
	SAY(u.release[0] >= '2' && u.release[0] <= '9' && strchr(u.release, '.') != 0);
	SAY(u.version[0] != 0 && u.machine[0] != 0 && u.nodename[0] != 0);
	char host[256];
	SAY(gethostname(host, sizeof host) == 0 && !strcmp(host, u.nodename));

	struct sysinfo si;
	SAY(sysinfo(&si) == 0);
	SAY(si.uptime > 0 && si.procs > 0 && si.mem_unit >= 1);
	SAY(si.totalram > 0 && si.freeram <= si.totalram);

	double load[3] = {-1, -1, -1};
	SAY(getloadavg(load, 3) == 3 && load[0] >= 0 && load[1] >= 0 && load[2] >= 0);
	SAY(getloadavg(load, 9) == 3);
	SAY(getloadavg(load, 1) == 1);

	long page = sysconf(_SC_PAGESIZE);
	SAY(page > 0);
	SAY(sysconf(_SC_PHYS_PAGES) > 0 && sysconf(_SC_AVPHYS_PAGES) > 0 && sysconf(_SC_AVPHYS_PAGES) <= sysconf(_SC_PHYS_PAGES));
	SAY(get_phys_pages() == sysconf(_SC_PHYS_PAGES) && get_avphys_pages() > 0);
	SAY(get_nprocs() >= 1 && get_nprocs_conf() >= get_nprocs() && sysconf(_SC_NPROCESSORS_ONLN) == get_nprocs());
	SAY(sysconf(_SC_OPEN_MAX) >= 256);
	SAY(sysconf(_SC_CHILD_MAX) > 0);
	printf("clk %ld posix %d job %ld saved %ld\n", sysconf(_SC_CLK_TCK), sysconf(_SC_VERSION) >= 200809L, sysconf(_SC_JOB_CONTROL) > 0, sysconf(_SC_SAVED_IDS));
	printf("ngroups %ld stream %d line %ld\n", sysconf(_SC_NGROUPS_MAX), sysconf(_SC_STREAM_MAX) >= 16, sysconf(_SC_LINE_MAX));
	printf("bc %ld %ld %ld %ld\n", sysconf(_SC_BC_BASE_MAX), sysconf(_SC_BC_DIM_MAX), sysconf(_SC_BC_SCALE_MAX), sysconf(_SC_BC_STRING_MAX));
	printf("sem %ld %d mqprio %ld rtsig %ld\n", sysconf(_SC_SEM_NSEMS_MAX), sysconf(_SC_SEM_VALUE_MAX) > 32767, sysconf(_SC_MQ_PRIO_MAX), sysconf(_SC_RTSIG_MAX));
	printf("getpw %ld getgr %ld keys %d iter %ld\n", sysconf(_SC_GETPW_R_SIZE_MAX), sysconf(_SC_GETGR_R_SIZE_MAX), sysconf(_SC_THREAD_KEYS_MAX) >= 128, sysconf(_SC_THREAD_DESTRUCTOR_ITERATIONS));
	SAY(sysconf(_SC_THREAD_STACK_MIN) > 0 && sysconf(_SC_ATEXIT_MAX) > 1000 && sysconf(_SC_PASS_MAX) > 0);
	SAY(sysconf(_SC_LEVEL1_DCACHE_LINESIZE) >= 0 && sysconf(_SC_LEVEL1_DCACHE_SIZE) >= 0);
	errno = 0;
	SAY(sysconf(100000) == -1 && errno == EINVAL);
	errno = 0;
	SAY(sysconf(-1) == -1 && errno == EINVAL);

	SAY(getauxval(AT_PAGESZ) == (unsigned long)page);
	printf("clktck %lu secure %lu\n", getauxval(AT_CLKTCK), getauxval(AT_SECURE));
	const unsigned char *r = (void *)getauxval(AT_RANDOM);
	SAY(r != 0 && (r[0] | r[1] | r[2] | r[3] | r[4] | r[5] | r[6] | r[7]));
	const char *fn = (void *)getauxval(AT_EXECFN);
	SAY(fn != 0 && strstr(fn, "program") != 0);
	SAY(getauxval(AT_UID) == getuid() && getauxval(AT_EGID) == getegid());
	errno = 0;
	SAY(getauxval(123456) == 0 && errno == ENOENT);
	long id = gethostid();
	SAY(gethostid() == id);
	return 0;
}
