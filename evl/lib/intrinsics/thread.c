/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2018, 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <sched.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <evl/compiler.h>
#include <evl/intrinsics/sys.h>
#include <evl/syscall.h>
#include <evl/factory-abi.h>
#include <evl/control-abi.h>
#include <evl/intrinsics/thread.h>
#include "internal.h"

__thread __attribute__ ((tls_model (EVL_TLS_MODEL)))
fundle_t __evl_current = EVL_NO_HANDLE;

__thread __attribute__ ((tls_model (EVL_TLS_MODEL)))
struct __evl_thread_sstate *__evl_current_sstate;

__thread __attribute__ ((tls_model (EVL_TLS_MODEL)))
char __evl_local_fmtbuf[EVL_FMTBUF_LEN];

void evli_clear_tls(void)
{
	__evl_current = EVL_NO_HANDLE;
	__evl_current_sstate = NULL;
}

int evli_attach_thread(struct evli_thread *thread,
		int flags, const char *fmt, va_list ap)
{
	struct evl_element_ids eids;
	char *name = NULL;
	int efd, ret;

	/*
	 * Cannot bind twice. Although the core would catch it, we can
	 * detect this issue early.
	 */
	if (__evl_current != EVL_NO_HANDLE)
		return -EBUSY;

	if (fmt) {
		ret = vasprintf(&name, fmt, ap);
		if (ret < 0)
			return -ENOMEM;
	}

	efd = evli_create_element(EVL_THREAD_DEV, name, NULL, flags, &eids);
	if (name)
		free(name);
	if (efd < 0)
		return efd;

	thread->sstate_offset = eids.sstate_offset;
	thread->fundle = eids.fundle;
	__evl_current_sstate = __evl_shared_memory + eids.sstate_offset;
	__evl_current = eids.fundle;

	return efd;
}

fundle_t evli_lookup_thread(pid_t vpid)
{
	struct evl_fundle_lookup lookup = { .vpid = vpid };
	int ret;

	ret = __evl_transparent_call(__evl_ctlfd, ioctl,
				EVL_CTLIOC_GET_FUNDLE_BYTID, &lookup);

	return ret ? EVL_NO_HANDLE : lookup.fundle;
}

static long long default_quantum = EVLI_RR_QUANTUM_NS;

void evli_init_default_quantum(void)
{
	FILE *fp;
	int ms;

	/*
	 * Use the kernel default for RR quantum, or 100ms if we can't
	 * figure it out from reading /proc/sys.
	 */
	fp = fopen("/proc/sys/kernel/sched_rr_timeslice_ms", "r");
	if (fp == NULL)
		return;

	if (fscanf(fp, "%d", &ms) == 1 && ms > 0)
		default_quantum = ms * 1000000LL;

	fclose(fp);
}

void evli_set_default_quantum(struct evl_sched_attrs *attrs)
{
	if (attrs->sched_policy != SCHED_RR ||
		attrs->sched_rr_quantum.tv_sec ||
		attrs->sched_rr_quantum.tv_nsec)
		return;

	attrs->sched_rr_quantum.tv_sec = default_quantum / 1000000000;
	attrs->sched_rr_quantum.tv_nsec = default_quantum % 1000000000;
}

int evli_set_schedattr(fundle_t fundle,
		const struct evl_sched_attrs *attrs)
{
	struct evl_sched_attrs _attrs = *attrs;

	evli_set_default_quantum(&_attrs);

	return __evl_transparent_functl(fundle,
					EVL_THRIOC_SET_SCHEDPARAM, &_attrs);
}

int evli_get_schedattr(fundle_t fundle,
		struct evl_sched_attrs *attrs)
{
	return __evl_transparent_functl(fundle,
					EVL_THRIOC_GET_SCHEDPARAM, attrs);
}

int evli_get_thread_state(fundle_t fundle,
			struct evl_thread_state *statebuf)
{
	return __evl_transparent_functl(fundle,
					EVL_THRIOC_GET_STATE, statebuf);
}

static int do_thread_mode(fundle_t fundle, int op,
			__u32 mask, __u32 *oldmask)
{
	__u32 val = mask;
	int ret;

	ret = __evl_transparent_functl(fundle, op, &val);
	if (ret)
		return ret;

	if (oldmask)
		*oldmask = val;

	return 0;
}

int evli_set_thread_mode(fundle_t fundle,
			__u32 mask, __u32 *oldmask)
{
	return do_thread_mode(fundle, EVL_THRIOC_SET_MODE, mask, oldmask);
}

int evli_clear_thread_mode(fundle_t fundle,
			__u32 mask, __u32 *oldmask)
{
	return do_thread_mode(fundle, EVL_THRIOC_CLEAR_MODE, mask, oldmask);
}

int evli_yield(void)
{
	return oob_functl(evli_current(), EVL_THRIOC_YIELD) ? -errno : 0;
}

int evli_get_cpu(void)
{
	__u32 cpu;
	int ret;

	ret = __evl_transparent_call(__evl_ctlfd, ioctl,
				EVL_CTLIOC_GET_CPU, &cpu);

	return ret ? -errno : (int)cpu;
}
