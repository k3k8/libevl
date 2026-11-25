/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_SYS_TIME_H
#define _EVL_COBALT_SYS_TIME_H

#include <sys/time.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, gettimeofday,
	(struct timeval *__restrict tv, void *__restrict tz));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_SYS_TIME_H */
