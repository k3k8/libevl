/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_INTRINSINCS_SIGNAL_H
#define _EVL_INTRINSINCS_SIGNAL_H

#include <time.h>
#include <evl/thread-abi.h>

#ifdef __cplusplus
extern "C" {
#endif

int evli_sigwait(__u64 set, const struct timespec *timeout,
		int flags, struct evl_siginfo *si);

int evli_sigsend(fundle_t fundle, int signo, int code,
		__u64 value, int flags);

int evli_sigpending(fundle_t fundle, __u64 *set);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_INTRINSINCS_SIGNAL_H */
