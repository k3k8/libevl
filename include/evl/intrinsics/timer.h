/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_INTRINSINCS_TIMER_H
#define _EVL_INTRINSINCS_TIMER_H

#include <time.h>
#include <evl/clock-abi.h>

#ifdef __cplusplus
extern "C" {
#endif

int evli_new_timer(int clockfd);

int evli_set_timer(int efd, int flags,
		const struct itimerspec *value,
		struct itimerspec *ovalue);

int evli_get_timer(int efd, struct itimerspec *value);

int evli_get_timer_overruns(int efd);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_INTRINSINCS_TIMER_H */
