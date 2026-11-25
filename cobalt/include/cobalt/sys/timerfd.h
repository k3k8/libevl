/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_SYS_TIMERFD_H
#define _EVL_COBALT_SYS_TIMERFD_H

#include <sys/timerfd.h>
#include <time.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, timerfd_create, (clockid_t clock_id, int flags));

COBALT_DECL(int, timerfd_settime,
	(int fd, int flags,
		const struct itimerspec *new_value,
		struct itimerspec *old_value));

COBALT_DECL(int, timerfd_gettime,
	(int fd, struct itimerspec *curr_value));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_SYS_TIMERFD_H */
