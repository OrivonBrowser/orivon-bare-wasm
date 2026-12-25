// getprotobyname_r and getprotobynumber_r, over the one table musl's plain calls read.
#define _GNU_SOURCE
#include <errno.h>
#include <netdb.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void __orivon_protoent_atfork(int who) {
  if (who < 0) pthread_mutex_lock(&lock);
  else if (!who) pthread_mutex_unlock(&lock);
  else lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
}

// The names, then the list of aliases, in the caller's buffer.
static int copy(const struct protoent *from, struct protoent *to, char *buffer, size_t size, struct protoent **result)
{
	size_t skip = -(uintptr_t)buffer & (sizeof(char *) - 1);
	size_t length = strlen(from->p_name) + 1;
	if (size < skip + sizeof(char *) + length) return ERANGE;
	char **aliases = (char **)(buffer + skip);
	char *name = buffer + skip + sizeof(char *);
	aliases[0] = 0;
	memcpy(name, from->p_name, length);
	to->p_name = name;
	to->p_aliases = aliases;
	to->p_proto = from->p_proto;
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
