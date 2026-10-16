/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/time.h>
#include "helpers.h"

int main(int argc, char *argv[])
{
	struct timespec now, date, delay;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("clock-sleep-errors:%d", getpid()));

	/*
	 * Check that we may only sleep on CLOCK_REALTIME and
	 * CLOCK_MONOTONIC.
	 */
	delay.tv_sec = 0;
	delay.tv_nsec = 1000000;
	ret = __EVL(clock_nanosleep)((clockid_t)1000, 0, &delay, NULL);
	__Texpr_assert(ret == EINVAL);
	ret = __EVL(clock_nanosleep)(CLOCK_THREAD_CPUTIME_ID, 0, &delay, NULL);
	__Texpr_assert(ret == EINVAL);
	ret = __EVL(clock_nanosleep)(CLOCK_MONOTONIC_RAW, 0, &delay, NULL);
	__Texpr_assert(ret == ENOTSUP);

	__Tcall_errno_assert(ret,
			__EVL(clock_gettime)(CLOCK_MONOTONIC_RAW, &now));
	timespec_add_ns(&date, &now, 1000000);
	ret = __EVL(clock_nanosleep)(CLOCK_MONOTONIC_RAW, TIMER_ABSTIME,
				&date, NULL);
	__Texpr_assert(ret == ENOTSUP);

	delay.tv_nsec = ONE_BILLION;
	ret = __EVL(clock_nanosleep)(CLOCK_MONOTONIC, 0, &delay, NULL);
	__Texpr_assert(ret == EINVAL);
	delay.tv_nsec = -1;
	ret = __EVL(clock_nanosleep)(CLOCK_REALTIME, 0, &delay, NULL);
	__Texpr_assert(ret == EINVAL);

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_MONOTONIC, &now));
	date.tv_sec = now.tv_sec + 1;
	date.tv_nsec = ONE_BILLION;
	ret = __EVL(clock_nanosleep)(CLOCK_MONOTONIC, TIMER_ABSTIME,
				&date, NULL);
	__Texpr_assert(ret == EINVAL);
	date.tv_nsec = -1;
	ret = __EVL(clock_nanosleep)(CLOCK_MONOTONIC, TIMER_ABSTIME,
				&date, NULL);
	__Texpr_assert(ret == EINVAL);
	/* Detect broken negative date. */
	date.tv_sec = -1;
	date.tv_nsec = 0;
	ret = __EVL(clock_nanosleep)(CLOCK_REALTIME, TIMER_ABSTIME,
				&date, NULL);
	__Texpr_assert(ret == EINVAL);

	delay.tv_sec = 0;
	delay.tv_nsec = ONE_BILLION;
	__Fcall_assert(ret, __EVL(nanosleep)(&delay, NULL));
	__Texpr_assert(errno == EINVAL);
	delay.tv_sec = -1;
	delay.tv_nsec = 0;
	__Fcall_assert(ret, __EVL(nanosleep)(&delay, NULL));
	__Texpr_assert(errno == EINVAL);

	return 0;
}
