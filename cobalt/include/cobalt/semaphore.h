/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_SEMAPHORE_H
#define _EVL_COBALT_SEMAPHORE_H

#include <semaphore.h>
#include <time.h>
#include <cobalt/wrappers.h>

#ifdef __cplusplus
extern "C" {
#endif

COBALT_DECL(int, sem_init,
	(sem_t *sem, int pshared, unsigned int value));

COBALT_DECL(int, sem_destroy, (sem_t *sem));

COBALT_DECL(int, sem_post, (sem_t *sem));

COBALT_DECL(int, sem_wait, (sem_t *sem));

COBALT_DECL(int, sem_timedwait,
	(sem_t *__restrict sem,
		const struct timespec *__restrict abs_timeout));

COBALT_DECL(int, sem_clockwait,
	(sem_t *__restrict sem,
		clockid_t clock_id,
		const struct timespec *__restrict abs_timeout));

COBALT_DECL(int, sem_trywait, (sem_t *sem));

COBALT_DECL(int, sem_getvalue,
	(sem_t *__restrict sem, int *__restrict value));

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_SEMAPHORE_H */
