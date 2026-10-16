/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_COBALT_TIME_H
#define _EVL_COBALT_TIME_H

#include <time.h>
#include <unistd.h>
#include <sys/time.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, clock_getres,
	(clockid_t clock_id, struct timespec *res));

COBALT_DECL(int, clock_gettime,
	(clockid_t clock_id, struct timespec *tp));

COBALT_DECL(int, clock_settime,
	(clockid_t clock_id, const struct timespec *tp));

COBALT_DECL(int, clock_nanosleep,
	(clockid_t clock_id, int flags,
		const struct timespec *request,
		struct timespec *remain));

COBALT_DECL(int, nanosleep,
	(const struct timespec *request,
		struct timespec *remain));

COBALT_DECL(unsigned int, sleep, (unsigned int seconds));

COBALT_DECL(int, usleep, (useconds_t usec));

COBALT_DECL(int, gettimeofday,
	(struct timeval *__restrict tv, void *__restrict tz));

COBALT_DECL(time_t, time, (time_t *tloc));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_TIME_H */
