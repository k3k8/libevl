/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_COBALT_COMPAT_INTERNAL_H
#define _EVL_COBALT_COMPAT_INTERNAL_H

#include <evl/sched-abi.h>
#include <cobalt/sched.h>
#include <cobalt/compat/sched.h>
#include "../internal.h"

void __evl_cobalt_ex_to_attrs(int policy,
			const struct sched_param_ex *param_ex,
			struct evl_sched_attrs *attrs);

void __evl_cobalt_ex_from_attrs(const struct evl_sched_attrs *attrs,
				struct sched_param_ex *param_ex);

void __evl_cobalt_ex_to_eparam(int policy,
			const struct sched_param_ex *param_ex,
			struct sched_eparam *eparam);

#endif /* _EVL_COBALT_COMPAT_INTERNAL_H */
