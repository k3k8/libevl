/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_COMPAT_SCHED_H
#define _EVL_COBALT_COMPAT_SCHED_H

#include <sched.h>
#include <sys/types.h>
#include <linux/types.h>
#include <evl/sched-abi.h>

struct xn_ts64 {
	__s64 tv_sec;
	__s64 tv_nsec;
};

struct __sched_rr_param {
	struct xn_ts64 __sched_rr_quantum;
};

struct __sched_tp_param {
	__s32 __sched_partition;
};

struct __sched_quota_param {
	__s32 __sched_group;
};

struct sched_param_ex {
	__s32 sched_priority;
	int: 32;
	union {
		struct __sched_rr_param rr;
		struct __sched_tp_param tp;
		struct __sched_quota_param quota;
	} sched_u;
};

#ifdef __cplusplus
extern "C" {
#endif

int sched_setscheduler_ex(pid_t pid, int policy,
			const struct sched_param_ex *param_ex);

int sched_getscheduler_ex(pid_t pid, int *policy_r,
			struct sched_param_ex *param_ex);

int sched_get_priority_min_ex(int policy);

int sched_get_priority_max_ex(int policy);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_COMPAT_SCHED_H */
