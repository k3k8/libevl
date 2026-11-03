/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <evl/intrinsics/clock.h>
#include <evl/intrinsics/thread.h>
#include <evl/intrinsics/timer.h>
#include <cobalt/time.h>
#include "internal.h"

static inline int fail(int err)
{
	errno = err;

	return -1;
}

COBALT_IMPL(int, timer_settime,
	(timer_t timerid, int flags,
		const struct itimerspec *__restrict new_value,
		struct itimerspec *__restrict old_value))
{
	int ret;

	if (flags & ~TIMER_ABSTIME)
		return fail(EINVAL);

	ret = evli_set_timer(__evl_cobalt_timer_fd(timerid),
			flags & TIMER_ABSTIME ? 0 : EVL_TFD_RELATIVE,
			new_value, old_value);

	return ret ? fail(-ret) : 0;
}

COBALT_IMPL(int, timer_gettime,
	(timer_t timerid, struct itimerspec *curr_value))
{
	int ret;

	ret = evli_get_timer(__evl_cobalt_timer_fd(timerid), curr_value);

	return ret ? fail(-ret) : 0;
}

COBALT_IMPL(int, timer_getoverrun, (timer_t timerid))
{
	int ret;

	ret = evli_get_timer_overruns(__evl_cobalt_timer_fd(timerid));
	if (ret < 0)
		return fail(-ret);

	return ret > DELAYTIMER_MAX ? DELAYTIMER_MAX : ret;
}

COBALT_IMPL(int, timer_create,
	(clockid_t clockid, struct sigevent *__restrict evp,
		timer_t *__restrict timerid))
{
	int signo = SIGALRM, flags = EVL_SIG_GROUP, fd, ret;
	fundle_t target = evli_current();
	union sigval sv;
	__u64 value = 0;

	if (!evli_is_builtin_clock(-clockid))
		return fail(EINVAL);

	if (evp) {
		switch (evp->sigev_notify) {
		case SIGEV_NONE:
			signo = 0;
			break;
		case SIGEV_SIGNAL:
			signo = evp->sigev_signo;
			break;
		case SIGEV_THREAD_ID:
			signo = evp->sigev_signo;
			flags = 0;
			target = __evl_cobalt_lookup_tid(evp->sigev_notify_thread_id);
			if (target == EVL_NO_HANDLE)
				return fail(EINVAL);
			break;
		default:
			return fail(EINVAL);
		}
		memcpy(&value, &evp->sigev_value, sizeof(evp->sigev_value));
	}

	if (signo && target == EVL_NO_HANDLE)
		return fail(EPERM);

	ret = __evl_cobalt_init();
	if (ret)
		return fail(-ret);

	fd = evli_new_timer(-clockid);
	if (fd < 0)
		return fail(-fd);

	if (evp == NULL) {
		memset(&sv, 0, sizeof(sv));
		sv.sival_int = fd;
		memcpy(&value, &sv, sizeof(sv));
	}

	if (signo) {
		ret = evli_set_timer_signal(fd, target, signo, fd, value, flags);
		if (ret) {
			close(fd);
			return fail(-ret);
		}
	}

	*timerid = __evl_cobalt_timer_id(fd);

	return 0;
}

COBALT_IMPL(int, timer_delete, (timer_t timerid))
{
	if (close(__evl_cobalt_timer_fd(timerid)))
		return fail(errno == EBADF ? EINVAL : errno);

	return 0;
}
