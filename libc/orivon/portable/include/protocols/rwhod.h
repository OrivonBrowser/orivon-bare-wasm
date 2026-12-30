#ifndef _PROTOCOLS_RWHOD_H
#define _PROTOCOLS_RWHOD_H

/* The datagram of the who service (UDP, port 513), as rwhod sends it and rwho, ruptime and xload read it. */

#include <stdint.h>
#include <paths.h>

struct outmp {
	char out_line[8];
	char out_name[8];
	int32_t out_time;
};

struct whod {
	char wd_vers;
	char wd_type;
	char wd_pad[2];
	int wd_sendtime;
	int wd_recvtime;
	char wd_hostname[32];
	int wd_loadav[3];
	int wd_boottime;
	struct whoent {
		struct outmp we_utmp;
		int we_idle;
	} wd_we[1024 / sizeof(struct whoent)];
};

#define WHODVERSION 1
#define WHODTYPE_STATUS 1

#ifndef _PATH_RWHODIR
#define _PATH_RWHODIR "/var/spool/rwho"
#endif

#endif
