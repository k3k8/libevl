/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>
#include <sys/time.h>
#include <evl/intrinsics/clock.h>
#include <cobalt/time.h>
#include "internal.h"

static inline int fail(int err)
{
	errno = err;

	return -1;
}

static inline bool is_evl_clock(clockid_t clock_id)
{
	return evli_is_builtin_clock(-clock_id);
}

COBALT_IMPL(int, clock_getres, (clockid_t clock_id, struct timespec *res))
{
	int ret;

	if (!is_evl_clock(clock_id))
		return clock_getres(clock_id, res);

	ret = evli_get_clock_resolution(-clock_id, res);

	return ret ? fail(-ret) : 0;
}

COBALT_IMPL(int, clock_gettime, (clockid_t clock_id, struct timespec *tp))
{
	int ret;

	if (!is_evl_clock(clock_id))
		return clock_gettime(clock_id, tp);

	ret = evli_read_clock(-clock_id, tp);

	return ret ? fail(-ret) : 0;
}

COBALT_IMPL(int, clock_settime,
	(clockid_t clock_id, const struct timespec *tp))
{
	int ret;

	if (!is_evl_clock(clock_id))
		return clock_settime(clock_id, tp);

	ret = evli_set_clock(-clock_id, tp);

	return ret ? fail(-ret) : 0;
}

static int do_nanosleep(clockid_t clock_id, int flags,
			const struct timespec *request,
			struct timespec *remain)
{
	int ret;

	switch (clock_id) {
	case CLOCK_REALTIME:
	case CLOCK_MONOTONIC:
		break;
	case CLOCK_MONOTONIC_RAW:
		return ENOTSUP;
	default:
		return EINVAL;
	}

	if (flags & TIMER_ABSTIME)
		ret = evli_sleep_until(-clock_id, request);
	else
		ret = evli_sleep_for(-clock_id, request, remain);

	return -ret;
}

COBALT_IMPL(int, clock_nanosleep,
	(clockid_t clock_id, int flags,
		const struct timespec *request, struct timespec *remain))
{
	return do_nanosleep(clock_id, flags, request, remain);
}

COBALT_IMPL(int, nanosleep,
	(const struct timespec *request, struct timespec *remain))
{
	int ret;

	ret = do_nanosleep(CLOCK_MONOTONIC, 0, request, remain);

	return ret ? fail(ret) : 0;
}

COBALT_IMPL(unsigned int, sleep, (unsigned int seconds))
{
	struct timespec delay, remain;
	int ret;

	delay.tv_sec = seconds;
	delay.tv_nsec = 0;
	ret = do_nanosleep(CLOCK_MONOTONIC, 0, &delay, &remain);
	if (!ret)
		return 0;

	if (ret != EINTR) {
		errno = ret;
		return seconds;
	}

	return remain.tv_sec + (remain.tv_nsec > 0); /* Round to next sec. */
}

COBALT_IMPL(int, usleep, (useconds_t usec))
{
	struct timespec delay;
	int ret;

	delay.tv_sec = usec / 1000000;
	delay.tv_nsec = (usec % 1000000) * 1000;
	ret = do_nanosleep(CLOCK_MONOTONIC, 0, &delay, NULL);

	return ret ? fail(ret) : 0;
}

COBALT_IMPL(int, gettimeofday,
	(struct timeval *__restrict tv, void *__restrict tz))
{
	struct timespec ts;
	int ret;

	if (tv == NULL)
		return 0;

	ret = evli_read_clock(EVL_CLOCK_REALTIME, &ts);
	if (ret)
		return fail(-ret);

	tv->tv_sec = ts.tv_sec;
	tv->tv_usec = ts.tv_nsec / 1000;

	return 0;
}

COBALT_IMPL(time_t, time, (time_t *tloc))
{
	struct timespec ts;
	int ret;

	ret = evli_read_clock(EVL_CLOCK_REALTIME, &ts);
	if (ret) {
		errno = -ret;
		return (time_t)-1;
	}

	if (tloc)
		*tloc = ts.tv_sec;

	return ts.tv_sec;
}
