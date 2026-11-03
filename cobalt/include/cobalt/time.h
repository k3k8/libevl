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
#include <signal.h>
#include <cobalt/wrappers.h>

#ifndef sigev_notify_thread_id	/* Grrr.. */
#define sigev_notify_thread_id	_sigev_un._tid
#endif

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

COBALT_DECL(int, timer_settime,
	(timer_t timerid, int flags,
		const struct itimerspec *__restrict new_value,
		struct itimerspec *__restrict old_value));

COBALT_DECL(int, timer_gettime,
	(timer_t timerid, struct itimerspec *curr_value));

COBALT_DECL(int, timer_getoverrun, (timer_t timerid));

COBALT_DECL(int, timer_create,
	(clockid_t clockid, struct sigevent *__restrict evp,
		timer_t *__restrict timerid));

COBALT_DECL(int, timer_delete, (timer_t timerid));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_TIME_H */
