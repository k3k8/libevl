/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/time.h>
#include "helpers.h"

static void check_clock(clockid_t clock_id)
{
	struct timespec ts, res;
	int ret;

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(clock_id, &ts));
	__Texpr_assert(ts.tv_nsec >= 0 && ts.tv_nsec < ONE_BILLION);
	__Tcall_errno_assert(ret, __EVL(clock_getres)(clock_id, &res));
	/* EVL clocks have sub-second resolution. */
	__Texpr_assert(res.tv_sec == 0 && res.tv_nsec > 0);
}

static void check_monotonic(clockid_t clock_id)
{
	struct timespec prev, now;
	int ret, n;

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(clock_id, &prev));

	/* No return to the future, Emmett. */
	for (n = 0; n < 1000; n++) {
		__Tcall_errno_assert(ret, __EVL(clock_gettime)(clock_id, &now));
		__Texpr_assert(now.tv_nsec >= 0 && now.tv_nsec < ONE_BILLION);
		__Texpr_assert(timespec_sub_ns(&now, &prev) >= 0);
		prev = now;
	}
}

int main(int argc, char *argv[])
{
	struct timespec ts, res, before, after;
	struct timeval tv;
	time_t t, tloc;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("clock-read:%d", getpid()));

	check_clock(CLOCK_REALTIME);
	check_clock(CLOCK_MONOTONIC);
	check_clock(CLOCK_MONOTONIC_RAW);
	check_monotonic(CLOCK_MONOTONIC);
	check_monotonic(CLOCK_MONOTONIC_RAW);

	/*
	 * We don't handle the CPU-time clocks, requests for these
	 * should go to the underlying *libc. Make sure they actually
	 * go through.
	 */
	__Tcall_errno_assert(ret,
			__EVL(clock_gettime)(CLOCK_THREAD_CPUTIME_ID, &ts));
	__Tcall_errno_assert(ret,
			__EVL(clock_getres)(CLOCK_PROCESS_CPUTIME_ID, &res));

	/* Make sure that gettimeofday() and time() both read CLOCK_REALTIME. */
	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_REALTIME, &before));
	__Tcall_errno_assert(ret, __EVL(gettimeofday)(&tv, NULL));
	t = __EVL(time)(&tloc);
	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_REALTIME, &after));
	__Texpr_assert(tv.tv_usec >= 0 && tv.tv_usec < 1000000);
	__Texpr_assert(tv.tv_sec >= before.tv_sec && tv.tv_sec <= after.tv_sec);
	__Texpr_assert(t != (time_t)-1 && t == tloc);
	__Texpr_assert(t >= before.tv_sec && t <= after.tv_sec);
	__Texpr_assert(__EVL(time)(NULL) >= t);
	/* gettimeofday() is expected to accept a NULL timeval. */
	__Tcall_errno_assert(ret, __EVL(gettimeofday)(NULL, NULL));

	/*
	 * Unknown clock ids should go through to the *libc, which is
	 * expected to reject them.
	 */
	__Fcall_assert(ret, __EVL(clock_gettime)((clockid_t)1000, &ts));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, __EVL(clock_getres)((clockid_t)1000, &res));
	__Texpr_assert(errno == EINVAL);

	/* CLOCK_MONOTONIC cannot be set. */
	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_MONOTONIC, &ts));
	__Fcall_assert(ret, __EVL(clock_settime)(CLOCK_MONOTONIC, &ts));
	__Texpr_assert(errno == EINVAL);
	/* CLOCK_REALTIME rejects an invalid date. */
	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_REALTIME, &ts));
	ts.tv_nsec = ONE_BILLION;
	__Fcall_assert(ret, __EVL(clock_settime)(CLOCK_REALTIME, &ts));
	__Texpr_assert(errno == EINVAL);

	return 0;
}
