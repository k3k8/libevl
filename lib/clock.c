/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2018 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <evl/clock.h>
#include <evl/intrinsics/clock.h>

int evl_read_clock(int clockfd, struct timespec *tp)
{
	return evli_read_clock(clockfd, tp);
}

int evl_set_clock(int clockfd, const struct timespec *tp)
{
	return evli_set_clock(clockfd, tp);
}

int evl_get_clock_resolution(int clockfd, struct timespec *tp)
{
	return evli_get_clock_resolution(clockfd, tp);
}

int evl_sleep_until(int clockfd, const struct timespec *timeout)
{
	return evli_sleep_until(clockfd, timeout);
}

int evl_usleep(useconds_t usecs)
{
	struct timespec delay;

	if (usecs > 1000000)
		return -EINVAL;

	if (usecs == 0)
		return 0;

	delay.tv_sec = usecs / 1000000;
	delay.tv_nsec = (usecs % 1000000) * 1000;

	return evli_sleep_for(EVL_CLOCK_MONOTONIC, &delay, NULL);
}
