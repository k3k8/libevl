/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stddef.h>
#include <sys/ioctl.h>
#include <evl/syscall.h>
#include <evl/intrinsics/thread.h>
#include <evl/intrinsics/signal.h>
#include "internal.h"

int evli_sigwait(__u64 set, const struct timespec *timeout,
		int flags, struct evl_siginfo *si)
{
	struct evl_sigwait_req req = {
		.set = set,
		.timeout_ptr = __evl_ptr64(timeout),
		.info_ptr = __evl_ptr64(si),
		.flags = flags,
	};
	int ret;

	if (evli_current() == EVL_NO_HANDLE)
		return -EPERM;

	ret = oob_functl(evli_current(), EVL_THRIOC_SIGWAIT, &req);

	return ret < 0 ? -errno : ret;
}

int evli_sigsend(fundle_t fundle, int signo, int code,
		__u64 value, int flags)
{
	struct evl_sigsend_req req = {
		.value = value,
		.signo = signo,
		.code = code,
		.flags = flags,
	};

	return __evl_transparent_functl(fundle, EVL_THRIOC_SIGSEND, &req);
}

int evli_sigpending(fundle_t fundle, __u64 *set)
{
	return __evl_transparent_functl(fundle, EVL_THRIOC_SIGPENDING, set);
}
