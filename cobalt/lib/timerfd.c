/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <sys/timerfd.h>
#include <evl/intrinsics/clock.h>
#include <evl/intrinsics/timer.h>
#include <cobalt/sys/timerfd.h>
#include "internal.h"

static inline int fail(int err)
{
	errno = err;

	return -1;
}

COBALT_IMPL(int, timerfd_create, (clockid_t clock_id, int flags))
{
	int fd, ret;

	if (flags & ~(TFD_NONBLOCK|TFD_CLOEXEC))
		return fail(EINVAL);

	if (!evli_is_builtin_clock(-clock_id))
		return fail(EINVAL);

	ret = __evl_cobalt_init();
	if (ret)
		return fail(-ret);

	fd = evli_new_timer(-clock_id);
	if (fd < 0)
		return fail(-fd);

	if (flags & TFD_NONBLOCK)
		fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);

	if (flags & TFD_CLOEXEC)
		fcntl(fd, F_SETFD, fcntl(fd, F_GETFD) | FD_CLOEXEC);

	return fd;
}

COBALT_IMPL(int, timerfd_settime,
	(int fd, int flags,
		const struct itimerspec *new_value,
		struct itimerspec *old_value))
{
	int ret;

	if (flags & ~TFD_TIMER_ABSTIME)
		return fail(EINVAL);

	ret = evli_set_timer(fd,
			flags & TFD_TIMER_ABSTIME ? 0 : EVL_TFD_RELATIVE,
			new_value, old_value);

	return ret ? fail(-ret) : 0;
}

COBALT_IMPL(int, timerfd_gettime, (int fd, struct itimerspec *curr_value))
{
	int ret;

	ret = evli_get_timer(fd, curr_value);

	return ret ? fail(-ret) : 0;
}
