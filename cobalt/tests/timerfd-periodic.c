/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <evl/syscall.h>
#include <cobalt/time.h>
#include <cobalt/sys/timerfd.h>
#include "helpers.h"

#define PERIOD_NS	1000000
#define NR_TICKS	10
#define WAIT_NS		20000000
#define MIN_OVERRUNS	10

int main(int argc, char *argv[])
{
	struct timespec delay = { .tv_nsec = WAIT_NS }, start;
	struct itimerspec its, oits;
	int tfd, efd, ret;
	__u64 ticks, n;

	__Tcall_assert(tfd, evl_attach_self("timerfd-periodic:%d", getpid()));

	__Tcall_errno_assert(efd, __EVL(timerfd_create)(CLOCK_MONOTONIC, 0));

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_MONOTONIC, &start));
	timespec_add_ns(&its.it_value, &start, PERIOD_NS);
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = PERIOD_NS;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, TFD_TIMER_ABSTIME,
							&its, NULL));

	/* We should be woken up on expiries. */
	for (n = 0; n < NR_TICKS; n += ticks) {
		__Tcall_errno_assert(ret, oob_read(efd, &ticks, sizeof(ticks)));
		__Texpr_assert(ticks >= 1);
	}

	__Tcall_errno_assert(ret, __EVL(timerfd_gettime)(efd, &its));
	__Texpr_assert(its.it_interval.tv_sec == 0 &&
		its.it_interval.tv_nsec == PERIOD_NS);
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec > 0);

	/* We expect expiries to pile up while nobody reads. */
	__Tcall_errno_assert(ret, __EVL(nanosleep)(&delay, NULL));
	__Tcall_errno_assert(ret, oob_read(efd, &ticks, sizeof(ticks)));
	__Texpr_assert(ticks >= MIN_OVERRUNS);

	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = 0;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, 0, &its, &oits));
	__Texpr_assert(oits.it_interval.tv_sec == 0 &&
		oits.it_interval.tv_nsec == PERIOD_NS);
	__Tcall_errno_assert(ret, __EVL(timerfd_gettime)(efd, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec == 0);
	__Texpr_assert(its.it_interval.tv_sec == 0 &&
		its.it_interval.tv_nsec == 0);

	/* Re-arm with a relative initial delay this time. */
	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = PERIOD_NS;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = PERIOD_NS;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, 0, &its, NULL));

	for (n = 0; n < NR_TICKS; n += ticks) {
		__Tcall_errno_assert(ret, oob_read(efd, &ticks, sizeof(ticks)));
		__Texpr_assert(ticks >= 1);
	}

	close(efd);

	return 0;
}
