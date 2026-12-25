#include <mqueue.h>
#include <unistd.h>

/* musl closes through the Linux call, which the host has no use for: a queue's descriptor is one of the program's own. */
int mq_close(mqd_t mqd)
{
	return close(mqd);
}
