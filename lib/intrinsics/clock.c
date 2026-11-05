/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2018, 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <evl/intrinsics/sys.h>
#include <evl/syscall.h>
#include <evl/intrinsics/clock.h>
#include "internal.h"

static int mono_clockfd = -ENXIO;
static int mono_raw_clockfd = -ENXIO;
static int real_clockfd = -ENXIO;

static int (*clock_reader)(clockid_t clk_id,
			struct timespec *tp) = clock_gettime;

void evli_set_clock_reader(int (*reader)(clockid_t clk_id,
					struct timespec *tp))
{
	clock_reader = reader;
}

int evli_clock_fd(int clockfd)
{
	switch (clockfd) {
	case EVL_CLOCK_MONOTONIC:
		return mono_clockfd;
	case EVL_CLOCK_MONOTONIC_RAW:
		return mono_raw_clockfd;
	case EVL_CLOCK_REALTIME:
		return real_clockfd;
	default:
		return clockfd;
	}
}

int evli_read_clock(int clockfd, struct timespec *tp)
{
	if (evli_is_builtin_clock(clockfd))
		return clock_reader(-clockfd, tp) ? -errno : 0;

	return oob_ioctl(clockfd, EVL_CLKIOC_GET_TIME, tp) ? -errno : 0;
}

int evli_set_clock(int clockfd, const struct timespec *tp)
{
	if (evli_is_builtin_clock(clockfd))
		return clock_settime(-clockfd, tp) ? -errno : 0;

	return __evl_transparent_call(clockfd, ioctl,
				EVL_CLKIOC_SET_TIME, tp);
}

int evli_get_clock_resolution(int clockfd, struct timespec *tp)
{
	if (evli_is_builtin_clock(clockfd))
		return clock_getres(-clockfd, tp) ? -errno : 0;

	return __evl_transparent_call(clockfd, ioctl,
				EVL_CLKIOC_GET_RES, tp);
}

int evli_sleep_until(int clockfd, const struct timespec *date)
{
	int ret;

	clockfd = evli_clock_fd(clockfd);
	if (clockfd < 0)
		return clockfd;

	ret = oob_ioctl(clockfd, EVL_CLKIOC_SLEEP, date);

	return ret ? -errno : 0;
}

int evli_sleep_for(int clockfd, const struct timespec *delay,
		struct timespec *remain)
{
	struct timespec now, date;
	int ret;

	if ((unsigned long)delay->tv_nsec >= 1000000000UL ||
		delay->tv_sec < 0)
		return -EINVAL;

	ret = evli_read_clock(clockfd, &now);
	if (ret)
		return ret;

	evli_timespec_add(&date, &now, delay);

	ret = evli_sleep_until(clockfd, &date);
	if (ret == -EINTR && remain) {
		if (evli_read_clock(clockfd, &now) ||
			now.tv_sec > date.tv_sec ||
			(now.tv_sec == date.tv_sec &&
				now.tv_nsec >= date.tv_nsec)) {
			remain->tv_sec = 0;
			remain->tv_nsec = 0;
		} else {
			evli_timespec_sub(remain, &date, &now);
		}
	}

	return ret;
}

void evli_detach_clocks(void)
{
	if (real_clockfd >= 0)
		close(real_clockfd);

	if (mono_raw_clockfd >= 0)
		close(mono_raw_clockfd);

	if (mono_clockfd >= 0)
		close(mono_clockfd);

	real_clockfd = -ENXIO;
	mono_raw_clockfd = -ENXIO;
	mono_clockfd = -ENXIO;
}

int evli_attach_clocks(void)
{
	struct timespec dummy;
	int ret;

	mono_clockfd = evli_open_element(EVL_CLOCK_DEV, O_RDWR,
					EVL_CLOCK_MONOTONIC_DEV);
	if (mono_clockfd < 0) {
		ret = mono_clockfd;
		goto fail;
	}

	mono_raw_clockfd = evli_open_element(EVL_CLOCK_DEV, O_RDWR,
					EVL_CLOCK_MONOTONIC_RAW_DEV);
	if (mono_raw_clockfd < 0) {
		ret = mono_raw_clockfd;
		goto fail;
	}

	real_clockfd = evli_open_element(EVL_CLOCK_DEV, O_RDWR,
					EVL_CLOCK_REALTIME_DEV);
	if (real_clockfd < 0) {
		ret = real_clockfd;
		goto fail;
	}

	/*
	 * On some architectures, the vDSO might have to mmap the
	 * clock source register(s) into the caller's address space
	 * upon first read call (ARM), which would trigger an in-band
	 * syscall from the vDSO code. Force a dummy read of the
	 * monotonic clock to map such register(s) now, so that we
	 * won't receive SIGDEBUG due to switching in-band
	 * inadvertently for this reason later on.
	 *
	 * Note: make sure to perform dummy readouts from the plain
	 * and raw monotonic clock bases since they might depend on
	 * distinct clock source devices, hence involve separate
	 * register mappings.
	 */
	evli_read_clock(EVL_CLOCK_MONOTONIC, &dummy);
	evli_read_clock(EVL_CLOCK_MONOTONIC_RAW, &dummy);

	return 0;
fail:
	evli_detach_clocks();

	return ret;
}
