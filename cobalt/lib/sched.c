/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdbool.h>
#include <memory.h>
#include <sched.h>
#include <evl/sched.h>
#include <evl/intrinsics/thread.h>
#include <cobalt/sched.h>
#include "internal.h"

static inline int fail(int err)
{
	errno = err;

	return -1;
}

COBALT_IMPL(int, sched_yield, (void))
{
	int ret;

	if (evli_current() != EVL_NO_HANDLE && !evli_is_inband())
		ret = -evli_yield();
	else
		ret = sched_yield() ? errno : 0;

	return ret ? fail(ret) : 0;
}

COBALT_IMPL(int, sched_get_priority_min, (int policy))
{
	switch (policy) {
	case SCHED_QUOTA:
	case SCHED_TP:
		return sched_get_priority_min(SCHED_FIFO);
	case SCHED_WEAK:
		return 0;
	default:
		return sched_get_priority_min(policy);
	}
}

COBALT_IMPL(int, sched_get_priority_max, (int policy))
{
	switch (policy) {
	case SCHED_QUOTA:
	case SCHED_TP:
	case SCHED_WEAK:
		return sched_get_priority_max(SCHED_FIFO);
	default:
		return sched_get_priority_max(policy);
	}
}

static int set_scheduler(pid_t pid, int policy,
			const struct sched_eparam *eparam, bool std_policy)
{
	struct evl_sched_attrs attrs, old;
	struct sched_param param;
	fundle_t fundle;
	int ret;

	fundle = __evl_cobalt_lookup_tid(pid);
	if (fundle == EVL_NO_HANDLE)
		return sched_setscheduler(pid, policy, &eparam->std);

	memset(&old, 0, sizeof(old));
	ret = evli_get_schedattr(fundle, &old);
	if (ret)
		return fail(__evl_cobalt_thread_error(ret));

	attrs = eparam->evl;
	attrs.sched_policy = policy;
	ret = evli_set_schedattr(fundle, &attrs);
	if (ret)
		return fail(__evl_cobalt_thread_error(ret));

	if (std_policy)
		return __evl_cobalt_std_policy(&old, &param);

	return old.sched_policy;
}

int sched_esetscheduler(pid_t pid, int policy,
			const struct sched_eparam *eparam)
{
	return set_scheduler(pid, policy, eparam, false);
}

COBALT_IMPL(int, sched_setscheduler,
	(pid_t pid, int policy, const struct sched_param *param))
{
	struct sched_eparam eparam;

	switch (policy) {
	case SCHED_BATCH:
	case SCHED_IDLE:
		policy = SCHED_OTHER;
		__fallthrough;
	case SCHED_OTHER:
	case SCHED_FIFO:
	case SCHED_RR:
	case SCHED_WEAK:
		break;
	default:
		return fail(EINVAL);
	}

	eparam.std = *param;
	memset(&eparam.evl, 0, sizeof(eparam.evl));
	eparam.evl.sched_priority = param->sched_priority;

	return set_scheduler(pid, policy, &eparam, true);
}

int sched_egetscheduler(pid_t pid, struct sched_eparam *eparam)
{
	int ret, policy;
	fundle_t fundle;

	fundle = __evl_cobalt_lookup_tid(pid);
	if (fundle == EVL_NO_HANDLE) {
		policy = sched_getscheduler(pid);
		if (policy < 0)
			return -1;
		if (sched_getparam(pid, &eparam->std))
			return -1;
		memset(&eparam->evl, 0, sizeof(eparam->evl));
		eparam->evl.sched_policy = policy;
		eparam->evl.sched_priority = eparam->std.sched_priority;
		return policy;
	}

	memset(&eparam->evl, 0, sizeof(eparam->evl));
	ret = evli_get_schedattr(fundle, &eparam->evl);
	if (ret)
		return fail(__evl_cobalt_thread_error(ret));

	eparam->std.sched_priority = eparam->evl.sched_priority;

	return eparam->evl.sched_policy;
}

COBALT_IMPL(int, sched_getscheduler, (pid_t pid))
{
	struct sched_eparam eparam;
	int policy;

	policy = sched_egetscheduler(pid, &eparam);
	if (policy < 0)
		return policy;

	return __evl_cobalt_std_policy(&eparam.evl, &eparam.std);
}
