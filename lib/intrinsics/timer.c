/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2019, 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <limits.h>
#include <sys/ioctl.h>
#include <evl/syscall.h>
#include <evl/intrinsics/clock.h>
#include <evl/intrinsics/timer.h>
#include "internal.h"

int evli_new_timer(int clockfd)
{
	int ret, efd = -1;

	clockfd = evli_clock_fd(clockfd);
	if (clockfd < 0)
		return clockfd;

	ret = ioctl(clockfd, EVL_CLKIOC_NEW_TIMER, &efd);
	if (ret)
		return -errno;

	return efd;
}

/*
 * The expiration date in @value is absolute, unless EVL_TFD_RELATIVE
 * is present in @flags. A zero date disarms the timer.
 */
int evli_set_timer(int efd, int flags,
		const struct itimerspec *value,
		struct itimerspec *ovalue)
{
	struct evl_timerfd_setreq sreq;

	sreq.value_ptr = __evl_kitimerspec_ptr64(value);
	sreq.ovalue_ptr = __evl_kitimerspec_ptr64(ovalue);
	sreq.flags = flags;
	sreq.__reserved = 0;

	return __evl_transparent_call(efd, ioctl, EVL_TFDIOC_SET, &sreq);
}

int evli_get_timer(int efd, struct itimerspec *value)
{
	return __evl_transparent_call(efd, ioctl, EVL_TFDIOC_GET, value);
}

/*
 * Return the overruns of a periodic timer since the last query.
 * CAUTION: this call resets the count.
 */
int evli_get_timer_overruns(int efd)
{
	__u32 overruns;
	int ret;

	ret = __evl_transparent_call(efd, ioctl,
				EVL_TFDIOC_GET_OVERRUNS, &overruns);
	if (ret)
		return ret;

	return overruns > INT_MAX ? INT_MAX : (int)overruns;
}

int evli_set_timer_signal(int efd, fundle_t target,
			int signo, int tid, __u64 value, int flags)
{
	struct evl_timerfd_sigreq req = {
		.value = value,
		.target = target,
		.signo = signo,
		.tid = tid,
		.flags = flags,
	};

	return __evl_transparent_call(efd, ioctl, EVL_TFDIOC_SET_SIGNAL, &req);
}
