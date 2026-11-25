/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2024 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_SCHED_H
#define _EVL_COBALT_SCHED_H

#include <sched.h>
#include <sys/types.h>
#include <evl/sched.h>
#include <cobalt/wrappers.h>

struct sched_eparam {
	struct sched_param std;
	struct evl_sched_attrs evl;
};

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, sched_yield, (void));

COBALT_DECL(int, sched_get_priority_min, (int policy));

COBALT_DECL(int, sched_get_priority_max, (int policy));

COBALT_DECL(int, sched_setscheduler,
	(pid_t pid, int policy, const struct sched_param *param));

COBALT_DECL(int, sched_getscheduler, (pid_t pid));

int sched_esetscheduler(pid_t pid, int policy,
			const struct sched_eparam *eparam);

int sched_egetscheduler(pid_t pid, struct sched_eparam *eparam);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_SCHED_H */
