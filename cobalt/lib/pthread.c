/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2024 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <memory.h>
#include <semaphore.h>
#include <stdint.h>
#include <time.h>
#include <evl/thread.h>
#include <evl/sched.h>
#include <evl/factory-abi.h>
#include <evl/intrinsics/thread.h>
#include <evl/intrinsics/signal.h>
#include <cobalt/pthread.h>
#include <evl/intrinsics/hashmap.h>
#include "internal.h"

/* pthread_t -> fundle map. */
static struct evli_hashmap thread_map = EVLI_HASHMAP_INITIALIZER;

struct spawn_args {
	const struct evl_sched_attrs *sched_attrs;
	void *(*start)(void *);
	void *arg;
	sem_t sync;
	int status;
};

fundle_t __evl_cobalt_lookup_thread(pthread_t ptid)
{
	if (pthread_equal(ptid, pthread_self()))
		return evli_current();

	return (fundle_t)evli_lookup_hashmap(&thread_map, (uintptr_t)ptid);
}

fundle_t __evl_cobalt_lookup_tid(pid_t tid)
{
	struct __evl_thread_sstate *sstate = evli_current_sstate();

	if (tid == 0 || (sstate && sstate->vpid == tid))
		return evli_current();

	return evli_lookup_thread(tid);
}

static void unregister_thread(void *data)
{
	/* The exit path runs in-band. Do not send SIGDEBUG for this. */
	evli_clear_thread_mode(evli_current(), EVL_T_WOSS, NULL);

	evli_remove_hashmap(&thread_map, (uintptr_t)pthread_self());
}

static void *pthread_tramp(void *p)
{
	struct spawn_args *spa = p;
	void *(*start)(void *);
	void *arg, *retval;
	int ret;

	/*
	 * CAUTION: the spawn args live on the stack of the parent.
	 * They may be gone once we post the sync semaphore. So read
	 * everything we need from them before posting.
	 */
	start = spa->start;
	arg = spa->arg;

	ret = evl_attach_thread(EVL_CLONE_SHAREABLE, NULL);
	if (ret < 0)
		goto fail;

	ret = evli_set_schedattr(evli_current(), spa->sched_attrs);
	if (ret)
		goto fail;

	ret = evli_insert_hashmap(&thread_map, (uintptr_t)pthread_self(),
				evli_current());
	if (ret)
		goto fail;

	spa->status = 0;
	sem_post(&spa->sync);

	pthread_cleanup_push(unregister_thread, NULL);
	evl_switch_oob();
	retval = start(arg);
	pthread_cleanup_pop(1);

	return retval;
fail:
	spa->status = ret;
	sem_post(&spa->sync);

	return NULL;
}

/*
 * Translate the in-band scheduling parameters of the caller to EVL
 * attributes, like evl_attach_thread() does.
 */
static void inherit_inband_sched(struct evl_sched_attrs *attrs)
{
	struct sched_param param;
	int policy;

	memset(attrs, 0, sizeof(*attrs));
	pthread_getschedparam(pthread_self(), &policy, &param);

	switch (policy) {
	case SCHED_FIFO:
	case SCHED_RR:
		attrs->sched_policy = policy;
		attrs->sched_priority = param.sched_priority;
		break;
	default:
		attrs->sched_policy = SCHED_OTHER;
		attrs->sched_priority = 0;
	}
}

static int inherit_sched(struct evl_sched_attrs *attrs)
{
	fundle_t fundle = evli_current();

	if (fundle == EVL_NO_HANDLE) {
		inherit_inband_sched(attrs);
		return 0;
	}

	memset(attrs, 0, sizeof(*attrs));

	return evli_get_schedattr(fundle, attrs);
}

int pthread_ecreate(pthread_t *__restrict pptid,
		const pthread_eattr_t *__restrict eattr,
		void *(*start)(void *), void *__restrict arg)
{
	int inheritsched = PTHREAD_INHERIT_SCHED, detachstate, ret;
	struct evl_sched_attrs sched_attrs;
	pthread_eattr_t default_eattr;
	struct timespec timeout;
	struct spawn_args spa;
	pthread_t ptid;

	if (eattr == NULL) {
		ret = pthread_eattr_init(&default_eattr);
		if (ret)
			return ret;
		eattr = &default_eattr;
	}

	pthread_attr_getinheritsched(&eattr->std, &inheritsched);
	if (inheritsched == PTHREAD_INHERIT_SCHED) {
		ret = inherit_sched(&sched_attrs);
		if (ret) {
			ret = -ret;
			goto out;
		}
	} else {
		sched_attrs = eattr->evl;
	}

	spa.sched_attrs = &sched_attrs;
	spa.start = start;
	spa.arg = arg;
	spa.status = -EAGAIN;
	sem_init(&spa.sync, 0, 0);

	ret = pthread_create(&ptid, &eattr->std, pthread_tramp, &spa);
	if (ret)
		goto out_sem;

	clock_gettime(CLOCK_REALTIME, &timeout);
	timeout.tv_sec += 5;

	for (;;) {
		ret = sem_timedwait(&spa.sync, &timeout);
		if (!ret)
			break;
		if (errno == EINTR)
			continue;
		ret = errno == ETIMEDOUT ? EAGAIN : errno;
		goto out_reap;
	}

	if (spa.status) {
		ret = -spa.status;
		goto out_reap;
	}

	*pptid = ptid;
	ret = 0;
	goto out_sem;

out_reap:
	/*
	 * The thread failed to attach. Reap it, so that we do not
	 * leave a zombie behind. A detached thread needs no reaping.
	 */
	pthread_attr_getdetachstate(&eattr->std, &detachstate);
	if (detachstate == PTHREAD_CREATE_JOINABLE)
		pthread_join(ptid, NULL);
out_sem:
	sem_destroy(&spa.sync);
out:
	if (eattr == &default_eattr)
		pthread_eattr_destroy(&default_eattr);

	return ret;
}

COBALT_IMPL(int, pthread_create,
	(pthread_t *__restrict pptid, const pthread_attr_t *__restrict attr,
		void *(*start)(void *arg), void *__restrict arg))
{
	struct sched_param param;
	pthread_eattr_t eattr;
	int policy;

	if (attr == NULL)
		return pthread_ecreate(pptid, NULL, start, arg);

	/*
	 * Passing a shallow copy of the attributes to the *libc is
	 * fine as long as we never destroy it.
	 */
	eattr.std = *attr;
	memset(&eattr.evl, 0, sizeof(eattr.evl));
	pthread_attr_getschedpolicy(attr, &policy);
	pthread_attr_getschedparam(attr, &param);
	eattr.evl.sched_policy = policy;
	eattr.evl.sched_priority = param.sched_priority;

	return pthread_ecreate(pptid, &eattr, start, arg);
}

/* EVL -> POSIX scheduling attributes translation. */
int __evl_cobalt_std_policy(const struct evl_sched_attrs *attrs,
			struct sched_param *param)
{
	param->sched_priority = attrs->sched_priority;

	switch (attrs->sched_policy) {
	case SCHED_WEAK:
		return attrs->sched_priority ? SCHED_FIFO : SCHED_OTHER;
	case SCHED_QUOTA:
	case SCHED_TP:
		return SCHED_FIFO;
	default:
		return attrs->sched_policy;
	}
}

int pthread_egetschedparam(pthread_t ptid, int *__restrict policy,
			struct sched_eparam *__restrict eparam)
{
	fundle_t fundle;
	int ret;

	fundle = __evl_cobalt_lookup_thread(ptid);
	if (fundle == EVL_NO_HANDLE) {
		ret = pthread_getschedparam(ptid, policy, &eparam->std);
		if (ret)
			return ret;
		memset(&eparam->evl, 0, sizeof(eparam->evl));
		eparam->evl.sched_policy = *policy;
		eparam->evl.sched_priority = eparam->std.sched_priority;
		return 0;
	}

	memset(&eparam->evl, 0, sizeof(eparam->evl));
	ret = evli_get_schedattr(fundle, &eparam->evl);
	if (ret)
		return __evl_cobalt_thread_error(ret);

	*policy = eparam->evl.sched_policy;
	__evl_cobalt_std_policy(&eparam->evl, &eparam->std);

	return 0;
}

COBALT_IMPL(int, pthread_getschedparam,
	(pthread_t ptid, int *__restrict policy,
		struct sched_param *__restrict param))
{
	struct sched_eparam eparam;
	int ret;

	ret = pthread_egetschedparam(ptid, policy, &eparam);
	if (ret)
		return ret;

	*policy = __evl_cobalt_std_policy(&eparam.evl, param);

	return 0;
}

int pthread_esetschedparam(pthread_t ptid, int policy,
			const struct sched_eparam *eparam)
{
	struct evl_sched_attrs attrs;
	fundle_t fundle;
	int ret;

	fundle = __evl_cobalt_lookup_thread(ptid);
	if (fundle == EVL_NO_HANDLE)
		return pthread_setschedparam(ptid, policy, &eparam->std);

	attrs = eparam->evl;
	attrs.sched_policy = policy;
	ret = evli_set_schedattr(fundle, &attrs);

	return ret ? __evl_cobalt_thread_error(ret) : 0;
}

COBALT_IMPL(int, pthread_setschedparam,
	(pthread_t ptid, int policy, const struct sched_param *param))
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
		/* Policies with extended parameters need the e-variant. */
		return EINVAL;
	}

	eparam.std = *param;
	memset(&eparam.evl, 0, sizeof(eparam.evl));
	eparam.evl.sched_priority = param->sched_priority;

	return pthread_esetschedparam(ptid, policy, &eparam);
}

COBALT_IMPL(int, pthread_setschedprio, (pthread_t ptid, int prio))
{
	struct evl_sched_attrs attrs;
	fundle_t fundle;
	int ret;

	fundle = __evl_cobalt_lookup_thread(ptid);
	if (fundle == EVL_NO_HANDLE)
		return pthread_setschedprio(ptid, prio);

	memset(&attrs, 0, sizeof(attrs));
	ret = evli_get_schedattr(fundle, &attrs);
	if (ret)
		return __evl_cobalt_thread_error(ret);

	attrs.sched_priority = prio;
	ret = evli_set_schedattr(fundle, &attrs);

	return ret ? __evl_cobalt_thread_error(ret) : 0;
}

COBALT_IMPL(int, pthread_kill, (pthread_t ptid, int sig))
{
	fundle_t fundle;
	int ret;

	fundle = __evl_cobalt_lookup_thread(ptid);
	if (fundle == EVL_NO_HANDLE)
		return pthread_kill(ptid, sig);

	ret = evli_sigsend(fundle, sig, SI_USER, 0, 0);

	return ret ? __evl_cobalt_thread_error(ret) : 0;
}

COBALT_IMPL(int, pthread_join, (pthread_t ptid, void **retval))
{
	/*
	 * The joined thread leaves the core when it exits, the *libc
	 * does the rest. The caller sleeps in-band until then.
	 */
	return pthread_join(ptid, retval);
}

COBALT_IMPL(int, pthread_yield, (void))
{
	int ret;

	if (evli_current() != EVL_NO_HANDLE && !evli_is_inband())
		return -evli_yield();

	ret = sched_yield();

	return ret ? errno : 0;
}
