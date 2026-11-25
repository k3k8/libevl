/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#pragma GCC system_header

#ifndef _EVL_COBALT_COMPAT_PTHREAD_H
#define _EVL_COBALT_COMPAT_PTHREAD_H

#include <pthread.h>
#include <cobalt/compat/sched.h>

#define PTHREAD_WARNSW			0x00004000
#define PTHREAD_LOCK_SCHED		0x00001000
#define PTHREAD_DISABLE_LOCKBREAK	0x00100000
#define PTHREAD_CONFORMING		0

typedef struct pthread_attr_ex {
	pthread_attr_t std;
	struct {
		int personality;
		int sched_policy;
		struct sched_param_ex sched_param;
	} nonstd;
} pthread_attr_ex_t;

#ifdef __cplusplus
extern "C" {
#endif

int pthread_setmode_np(int clrmask, int setmask, int *mode_r);

int pthread_create_ex(pthread_t *ptid_r,
		const pthread_attr_ex_t *attr_ex,
		void *(*start)(void *),
		void *arg);

int pthread_getschedparam_ex(pthread_t ptid, int *pol,
			struct sched_param_ex *par);

int pthread_setschedparam_ex(pthread_t ptid, int pol,
			const struct sched_param_ex *par);

int pthread_attr_init_ex(pthread_attr_ex_t *attr_ex);

int pthread_attr_destroy_ex(pthread_attr_ex_t *attr_ex);

int pthread_attr_setschedpolicy_ex(pthread_attr_ex_t *attr_ex,
				int policy);

int pthread_attr_getschedpolicy_ex(const pthread_attr_ex_t *attr_ex,
				int *policy);

int pthread_attr_setschedparam_ex(pthread_attr_ex_t *attr_ex,
				const struct sched_param_ex *param_ex);

int pthread_attr_getschedparam_ex(const pthread_attr_ex_t *attr_ex,
				struct sched_param_ex *param_ex);

int pthread_attr_setinheritsched_ex(pthread_attr_ex_t *attr_ex,
				int inheritsched);

int pthread_attr_getinheritsched_ex(const pthread_attr_ex_t *attr_ex,
				int *inheritsched);

int pthread_attr_setdetachstate_ex(pthread_attr_ex_t *attr_ex,
				int detachstate);

int pthread_attr_getdetachstate_ex(const pthread_attr_ex_t *attr_ex,
				int *detachstate);

int pthread_attr_setstacksize_ex(pthread_attr_ex_t *attr_ex,
				size_t stacksize);

int pthread_attr_getstacksize_ex(const pthread_attr_ex_t *attr_ex,
				size_t *stacksize);

int pthread_attr_setscope_ex(pthread_attr_ex_t *attr_ex,
			int scope);

int pthread_attr_getscope_ex(const pthread_attr_ex_t *attr_ex,
			int *scope);

int pthread_attr_setpersonality_ex(pthread_attr_ex_t *attr_ex,
				int personality);

int pthread_attr_getpersonality_ex(const pthread_attr_ex_t *attr_ex,
				int *personality);

#ifdef __cplusplus
}
#endif

#endif /* _EVL_COBALT_COMPAT_PTHREAD_H */
