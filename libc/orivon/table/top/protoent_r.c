// getprotobyname_r, getprotobynumber_r and getprotoent_r, over the one table musl's plain calls read.
#define _GNU_SOURCE
#include <errno.h>
#include <netdb.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include "orivon_pack.h"

extern int __orivon_proto_place;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void __orivon_protoent_atfork(int who) {
  if (who < 0) pthread_mutex_lock(&lock);
  else if (!who) pthread_mutex_unlock(&lock);
  else lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
}

static int copy(const struct protoent *from, struct protoent *to, char *buffer, size_t size, struct protoent **result)
{
	struct pack p = __pack(buffer, size);
	struct protoent made = *from;
	made.p_aliases = __pack_list(&p, from->p_aliases);
	made.p_name = __pack_text(&p, from->p_name);
	if (!p.full) __pack_texts(&p, made.p_aliases);
	if (p.full) return ERANGE;
	*to = made;
	*result = to;
	return 0;
}

int getprotobyname_r(const char *name, struct protoent *entry, char *buffer, size_t size, struct protoent **result)
{
	*result = 0;
	pthread_mutex_lock(&lock);
	struct protoent *found = getprotobyname(name);
	int error = found ? copy(found, entry, buffer, size, result) : ENOENT;
	pthread_mutex_unlock(&lock);
	return error == ENOENT ? 0 : error;
}

int getprotobynumber_r(int number, struct protoent *entry, char *buffer, size_t size, struct protoent **result)
{
	*result = 0;
	pthread_mutex_lock(&lock);
	struct protoent *found = getprotobynumber(number);
	int error = found ? copy(found, entry, buffer, size, result) : ENOENT;
	pthread_mutex_unlock(&lock);
	return error == ENOENT ? 0 : error;
}

// An entry the buffer has no room for is given again to the next call, as glibc does.
int getprotoent_r(struct protoent *entry, char *buffer, size_t size, struct protoent **result)
{
	*result = 0;
	pthread_mutex_lock(&lock);
	int place = __orivon_proto_place;
	struct protoent *found = getprotoent();
	int error = found ? copy(found, entry, buffer, size, result) : ENOENT;
	if (error == ERANGE) __orivon_proto_place = place;
	pthread_mutex_unlock(&lock);
	return error;
}
