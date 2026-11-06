/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2019 Philippe Gerum  <rpm@xenomai.org>
 */

#include <evl/timer.h>
#include <evl/intrinsics/timer.h>

int evl_new_timer(int clockfd)
{
	return evli_new_timer(clockfd);
}

int evl_set_timer(int efd,
		const struct itimerspec *value,
		struct itimerspec *ovalue)
{
	return evli_set_timer(efd, 0, value, ovalue);
}

int evl_get_timer(int efd, struct itimerspec *value)
{
	return evli_get_timer(efd, value);
}
