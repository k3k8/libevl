/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/time.h>
#include "helpers.h"

#define DELAY_NS	2000000

static void sleep_relative(clockid_t clock_id)
{
	struct timespec delay;
	int ret;

	delay.tv_sec = 0;
	delay.tv_nsec = DELAY_NS;
	ret = __EVL(clock_nanosleep)(clock_id, 0, &delay, NULL);
	__Texpr_assert(ret == 0);
}

static void sleep_absolute(clockid_t clock_id)
{
	struct timespec now, date;
	int ret;

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(clock_id, &now));
	timespec_add_ns(&date, &now, DELAY_NS);
	ret = __EVL(clock_nanosleep)(clock_id, TIMER_ABSTIME, &date, NULL);
	__Texpr_assert(ret == 0);

	/* An attempt to sleep until a date in the past returns immediately. */
	date.tv_sec = 0;
	date.tv_nsec = 0;
	ret = __EVL(clock_nanosleep)(clock_id, TIMER_ABSTIME, &date, NULL);
	__Texpr_assert(ret == 0);
}

int main(int argc, char *argv[])
{
	struct timespec delay, remain;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("clock-sleep:%d", getpid()));

	sleep_relative(CLOCK_MONOTONIC);
	sleep_relative(CLOCK_REALTIME);
	sleep_absolute(CLOCK_MONOTONIC);
	sleep_absolute(CLOCK_REALTIME);

	delay.tv_sec = 0;
	delay.tv_nsec = DELAY_NS;
	__Tcall_errno_assert(ret, __EVL(nanosleep)(&delay, NULL));

	/* Make sure we can ask for the sleep remainder. */
	__Tcall_errno_assert(ret, __EVL(nanosleep)(&delay, &remain));

	__Tcall_errno_assert(ret, __EVL(usleep)(DELAY_NS / 1000));

	/* sleep(0) should return zero at once. */
	__Texpr_assert(__EVL(sleep)(0) == 0);

	/* NULL delay does not block. */
	delay.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(nanosleep)(&delay, NULL));

	return 0;
}
