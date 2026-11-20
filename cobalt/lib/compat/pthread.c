/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <evl/thread.h>
#include <evl/thread-abi.h>
#include <evl/intrinsics/thread.h>
#include <cobalt/pthread.h>
#include <cobalt/compat/pthread.h>
#include "internal.h"

int pthread_setmode_np(int clrmask, int setmask, int *mode_r)
{
	fundle_t self = evli_current();
	__u32 oldmask = 0;
	int ret;

	if ((clrmask | setmask) &
		(PTHREAD_LOCK_SCHED|PTHREAD_DISABLE_LOCKBREAK))
		return ENOTSUP;

	if ((clrmask | setmask) & ~PTHREAD_WARNSW)
		return EINVAL;

	if (self == EVL_NO_HANDLE)
		return EPERM;

	ret = evli_clear_thread_mode(self,
			clrmask & PTHREAD_WARNSW ? EVL_T_WOSS : 0, &oldmask);
	if (!ret && (setmask & PTHREAD_WARNSW))
		ret = evli_set_thread_mode(self, EVL_T_WOSS|EVL_T_HMSIG, NULL);
	if (ret)
		return -ret;

	if (mode_r)
		*mode_r = oldmask & EVL_T_WOSS ? PTHREAD_WARNSW : 0;

	return 0;
}

int pthread_create_ex(pthread_t *ptid_r,
		const pthread_attr_ex_t *attr_ex,
		void *(*start)(void *),
		void *arg)
{
	pthread_eattr_t eattr;

	if (attr_ex == NULL)
		return pthread_ecreate(ptid_r, NULL, start, arg);

	eattr.std = attr_ex->std;
	__evl_cobalt_ex_to_attrs(attr_ex->nonstd.sched_policy,
		&attr_ex->nonstd.sched_param, &eattr.evl);

	return pthread_ecreate(ptid_r, &eattr, start, arg);
}

int pthread_getschedparam_ex(pthread_t ptid, int *pol,
			struct sched_param_ex *par)
{
	struct sched_eparam eparam;
	int ret;

	ret = pthread_egetschedparam(ptid, pol, &eparam);
	if (ret)
		return ret;

	__evl_cobalt_ex_from_attrs(&eparam.evl, par);

	return 0;
}

int pthread_setschedparam_ex(pthread_t ptid, int pol,
			const struct sched_param_ex *par)
{
	struct sched_eparam eparam;

	__evl_cobalt_ex_to_eparam(pol, par, &eparam);

	return pthread_esetschedparam(ptid, pol, &eparam);
}

int pthread_attr_init_ex(pthread_attr_ex_t *attr_ex)
{
	int ret;

	ret = __EVL(pthread_attr_init)(&attr_ex->std);
	if (ret)
		return ret;

	attr_ex->nonstd.personality = 0;
	attr_ex->nonstd.sched_policy = SCHED_OTHER;
	memset(&attr_ex->nonstd.sched_param, 0,
		sizeof(attr_ex->nonstd.sched_param));

	return 0;
}

int pthread_attr_destroy_ex(pthread_attr_ex_t *attr_ex)
{
	return pthread_attr_destroy(&attr_ex->std);
}

int pthread_attr_setschedpolicy_ex(pthread_attr_ex_t *attr_ex,
				int policy)
{
	attr_ex->nonstd.sched_policy = policy;

	return 0;
}

int pthread_attr_getschedpolicy_ex(const pthread_attr_ex_t *attr_ex,
				int *policy)
{
	*policy = attr_ex->nonstd.sched_policy;

	return 0;
}

int pthread_attr_setschedparam_ex(pthread_attr_ex_t *attr_ex,
				const struct sched_param_ex *param_ex)
{
	attr_ex->nonstd.sched_param = *param_ex;

	return 0;
}

int pthread_attr_getschedparam_ex(const pthread_attr_ex_t *attr_ex,
				struct sched_param_ex *param_ex)
{
	*param_ex = attr_ex->nonstd.sched_param;

	return 0;
}

int pthread_attr_setinheritsched_ex(pthread_attr_ex_t *attr_ex,
				int inheritsched)
{
	return pthread_attr_setinheritsched(&attr_ex->std, inheritsched);
}

int pthread_attr_getinheritsched_ex(const pthread_attr_ex_t *attr_ex,
				int *inheritsched)
{
	return pthread_attr_getinheritsched(&attr_ex->std, inheritsched);
}

int pthread_attr_setdetachstate_ex(pthread_attr_ex_t *attr_ex,
				int detachstate)
{
	return pthread_attr_setdetachstate(&attr_ex->std, detachstate);
}

int pthread_attr_getdetachstate_ex(const pthread_attr_ex_t *attr_ex,
				int *detachstate)
{
	return pthread_attr_getdetachstate(&attr_ex->std, detachstate);
}

int pthread_attr_setstacksize_ex(pthread_attr_ex_t *attr_ex,
				size_t stacksize)
{
	return pthread_attr_setstacksize(&attr_ex->std, stacksize);
}

int pthread_attr_getstacksize_ex(const pthread_attr_ex_t *attr_ex,
				size_t *stacksize)
{
	return pthread_attr_getstacksize(&attr_ex->std, stacksize);
}

int pthread_attr_setscope_ex(pthread_attr_ex_t *attr_ex,
			int scope)
{
	return pthread_attr_setscope(&attr_ex->std, scope);
}

int pthread_attr_getscope_ex(const pthread_attr_ex_t *attr_ex,
			int *scope)
{
	return pthread_attr_getscope(&attr_ex->std, scope);
}

int pthread_attr_setpersonality_ex(pthread_attr_ex_t *attr_ex,
				int personality)
{
	attr_ex->nonstd.personality = personality;

	return 0;
}

int pthread_attr_getpersonality_ex(const pthread_attr_ex_t *attr_ex,
				int *personality)
{
	*personality = attr_ex->nonstd.personality;

	return 0;
}
