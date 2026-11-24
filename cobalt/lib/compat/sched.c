/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <string.h>
#include <cobalt/sched.h>
#include <cobalt/compat/sched.h>
#include "internal.h"

void __evl_cobalt_ex_to_attrs(int policy,
			const struct sched_param_ex *param_ex,
			struct evl_sched_attrs *attrs)
{
	memset(attrs, 0, sizeof(*attrs));
	attrs->sched_policy = policy;
	attrs->sched_priority = param_ex->sched_priority;

	switch (policy) {
	case SCHED_RR:
		attrs->sched_rr_quantum.tv_sec =
			param_ex->sched_rr_quantum.tv_sec;
		attrs->sched_rr_quantum.tv_nsec =
			param_ex->sched_rr_quantum.tv_nsec;
		break;
	case SCHED_TP:
		attrs->sched_tp_partition = param_ex->sched_tp_partition;
		break;
	case SCHED_QUOTA:
		attrs->sched_quota_group = param_ex->sched_quota_group;
		break;
	}
}

void __evl_cobalt_ex_from_attrs(const struct evl_sched_attrs *attrs,
				struct sched_param_ex *param_ex)
{
	memset(param_ex, 0, sizeof(*param_ex));
	param_ex->sched_priority = attrs->sched_priority;

	switch (attrs->sched_policy) {
	case SCHED_RR:
		param_ex->sched_rr_quantum.tv_sec =
			attrs->sched_rr_quantum.tv_sec;
		param_ex->sched_rr_quantum.tv_nsec =
			attrs->sched_rr_quantum.tv_nsec;
		break;
	case SCHED_TP:
		param_ex->sched_tp_partition = attrs->sched_tp_partition;
		break;
	case SCHED_QUOTA:
		param_ex->sched_quota_group = attrs->sched_quota_group;
		break;
	}
}

void __evl_cobalt_ex_to_eparam(int policy,
			const struct sched_param_ex *param_ex,
			struct sched_eparam *eparam)
{
	__evl_cobalt_ex_to_attrs(policy, param_ex, &eparam->evl);
	memset(&eparam->std, 0, sizeof(eparam->std));
	eparam->std.sched_priority = param_ex->sched_priority;
}

int sched_setscheduler_ex(pid_t pid, int policy,
			const struct sched_param_ex *param_ex)
{
	struct sched_eparam eparam;
	int ret;

	__evl_cobalt_ex_to_eparam(policy, param_ex, &eparam);
	ret = sched_esetscheduler(pid, policy, &eparam);

	return ret < 0 ? ret : 0;
}

int sched_getscheduler_ex(pid_t pid, int *policy_r,
			struct sched_param_ex *param_ex)
{
	struct sched_eparam eparam;
	int policy;

	policy = sched_egetscheduler(pid, &eparam);
	if (policy < 0)
		return -1;

	*policy_r = policy;
	__evl_cobalt_ex_from_attrs(&eparam.evl, param_ex);

	return 0;
}

int sched_get_priority_min_ex(int policy)
{
	return __EVL(sched_get_priority_min)(policy);
}

int sched_get_priority_max_ex(int policy)
{
	return __EVL(sched_get_priority_max)(policy);
}
