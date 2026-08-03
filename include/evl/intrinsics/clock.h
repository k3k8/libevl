/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_INTRINSINCS_CLOCK_H
#define _EVL_INTRINSINCS_CLOCK_H

#include <time.h>
#include <stdbool.h>
#include <evl/clock-abi.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline bool evli_is_builtin_clock(int clockfd)
{
	switch (clockfd) {
	case EVL_CLOCK_MONOTONIC:
	case EVL_CLOCK_MONOTONIC_RAW:
	case EVL_CLOCK_REALTIME:
		return true;
	default:
		return false;
	}
}

static inline void evli_timespec_add(struct timespec *__restrict r,
				const struct timespec *__restrict a,
				const struct timespec *__restrict b)
{
	r->tv_sec = a->tv_sec + b->tv_sec;
	r->tv_nsec = a->tv_nsec + b->tv_nsec;
	if (r->tv_nsec >= 1000000000L) {
		r->tv_sec++;
		r->tv_nsec -= 1000000000L;
	}
}

static inline void evli_timespec_sub(struct timespec *__restrict r,
				const struct timespec *__restrict a,
				const struct timespec *__restrict b)
{
	r->tv_sec = a->tv_sec - b->tv_sec;
	r->tv_nsec = a->tv_nsec - b->tv_nsec;
	if (r->tv_nsec < 0) {
		r->tv_sec--;
		r->tv_nsec += 1000000000L;
	}
}

static inline void evli_timespec_add_ns(struct timespec *__restrict r,
					const struct timespec *__restrict t,
					unsigned long long ns)
{
	struct timespec delay = {
		.tv_sec = ns / 1000000000ULL,
		.tv_nsec = ns % 1000000000ULL,
	};

	evli_timespec_add(r, t, &delay);
}

int evli_attach_clocks(void);

void evli_detach_clocks(void);

void evli_set_clock_reader(int (*reader)(clockid_t clk_id,
					struct timespec *tp));

int evli_clock_fd(int clockfd);

int evli_read_clock(int clockfd, struct timespec *tp);

int evli_set_clock(int clockfd, const struct timespec *tp);

int evli_get_clock_resolution(int clockfd, struct timespec *tp);

int evli_sleep_until(int clockfd, const struct timespec *date);

int evli_sleep_for(int clockfd, const struct timespec *delay,
		struct timespec *remain);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_INTRINSINCS_CLOCK_H */
