/* pause, and the cancellation points that are in musl's own half. */
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include "pthread_impl.h"
#include "futex.h"
#include "orivon_signals.h"

int pause(void)
{
	int caught = __sig_caught;
	while (__sig_caught == caught) {
		__pthread_testcancel();
		__wasilibc_futex_wait_wasix(&__sig_caught, FUTEX_WAIT, caught, -1);
	}
	errno = EINTR;
	return -1;
}
