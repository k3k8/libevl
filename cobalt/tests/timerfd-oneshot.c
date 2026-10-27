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

#define DELAY_NS	2000000

int main(int argc, char *argv[])
{
	struct itimerspec its, oits;
	struct timespec now, date;
	int tfd, efd, ret;
	__u64 ticks;
	__u32 tick;

	__Tcall_assert(tfd, evl_attach_self("timerfd-oneshot:%d", getpid()));

	__Tcall_errno_assert(efd, __EVL(timerfd_create)(CLOCK_MONOTONIC, 0));
	__Tcall_errno_assert(ret, __EVL(timerfd_gettime)(efd, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec == 0);
	__Texpr_assert(its.it_interval.tv_sec == 0 &&
		its.it_interval.tv_nsec == 0);

	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = DELAY_NS;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, 0, &its, &oits));
	__Texpr_assert(oits.it_value.tv_sec == 0 && oits.it_value.tv_nsec == 0);
	__Tcall_errno_assert(ret, __EVL(timerfd_gettime)(efd, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec > 0 &&
		its.it_value.tv_nsec <= DELAY_NS);
	__Texpr_assert(its.it_interval.tv_sec == 0 &&
		its.it_interval.tv_nsec == 0);
	/* Expiries are waited for out-of-band. */
	__Tcall_errno_assert(ret, oob_read(efd, &ticks, sizeof(ticks)));
	__Texpr_assert(ret == sizeof(ticks) && ticks == 1);
	/* Once expired, a one-shot timer should be disarmed. */
	__Tcall_errno_assert(ret, __EVL(timerfd_gettime)(efd, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec == 0);

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_MONOTONIC, &now));
	timespec_add_ns(&date, &now, DELAY_NS);
	its.it_value = date;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, TFD_TIMER_ABSTIME,
							&its, NULL));
	__Tcall_errno_assert(ret, oob_read(efd, &ticks, sizeof(ticks)));
	__Texpr_assert(ticks == 1);

	its.it_value.tv_sec = 1;
	its.it_value.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, 0, &its, NULL));
	/* Disarming with a zero value should report the time left. */
	its.it_value.tv_sec = 0;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, 0, &its, &oits));
	__Texpr_assert(oits.it_value.tv_sec > 0 || oits.it_value.tv_nsec > 0);
	__Texpr_assert(oits.it_value.tv_sec < 1 ||
		(oits.it_value.tv_sec == 1 && oits.it_value.tv_nsec == 0));
	__Tcall_errno_assert(ret, __EVL(timerfd_gettime)(efd, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec == 0);

	/* The expiry count should only be read as a 64-bit value. */
	__Fcall_assert(ret, oob_read(efd, &tick, sizeof(tick)));
	__Texpr_assert(errno == EINVAL);
	/* TFD_TIMER_CANCEL_ON_SET should not be accepted (unsupported). */
	__Fcall_assert(ret, __EVL(timerfd_settime)(efd, TFD_TIMER_CANCEL_ON_SET,
						&its, NULL));
	__Texpr_assert(errno == EINVAL);
	its.it_value.tv_nsec = ONE_BILLION;
	__Fcall_assert(ret, __EVL(timerfd_settime)(efd, 0, &its, NULL));
	__Texpr_assert(errno == EINVAL);
	close(efd);

	__Tcall_errno_assert(efd, __EVL(timerfd_create)(CLOCK_REALTIME,
						TFD_NONBLOCK|TFD_CLOEXEC));
	__Fcall_assert(ret, oob_read(efd, &ticks, sizeof(ticks)));
	__Texpr_assert(errno == EAGAIN);
	close(efd);

	__Fcall_assert(efd, __EVL(timerfd_create)((clockid_t)1000, 0));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(efd, __EVL(timerfd_create)(CLOCK_MONOTONIC, 0x100));
	__Texpr_assert(errno == EINVAL);

	return 0;
}
