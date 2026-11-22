/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>
#include <pthread.h>
#include <evl/sys.h>
#include <evl/syscall.h>
#include <evl/clock.h>
#include <evl/monitor-abi.h>
#include <evl/intrinsics/event.h>
#include <evl/intrinsics/thread.h>
#include <cobalt/cond.h>
#include "internal.h"

static inline struct __evl_cobalt_cond_desc *to_evl(pthread_cond_t *cond)
{
	return __evl_from_std(cond, struct __evl_cobalt_cond);
}

static inline struct __evl_cobalt_mutex_desc *
mutex_to_evl(pthread_mutex_t *mutex)
{
	return __evl_from_std(mutex, struct __evl_cobalt_mutex);
}

static inline unsigned int get_magic(struct __evl_cobalt_cond_desc *c)
{
	return __evl_cobalt_get_magic(&c->magic);
}

static inline void set_magic(struct __evl_cobalt_cond_desc *c,
			unsigned int magic)
{
	__evl_cobalt_set_magic(&c->magic, magic);
}

static int create_cond(struct __evl_cobalt_cond_desc *c, int clockfd,
		int clone_flags, const char *name)
{
	struct evl_monitor_attrs attrs;
	struct evl_element_ids eids;
	int efd, ret;

	ret = __evl_cobalt_init();
	if (ret)
		return ret;

	attrs.type = EVL_MONITOR_EVENT;
	attrs.protocol = EVL_EVENT_GATED;
	attrs.clockfd = clockfd;
	attrs.initval = 0;
	efd = evl_create_element(EVL_MONITOR_DEV, name, &attrs,
				clone_flags, &eids);
	if (efd < 0)
		return efd;

	evli_init_event(&c->event, eids.sstate_offset);
	c->efd = efd;
	c->creator = getpid();
	set_magic(c, __COBALT_COND_ACTIVE_MAGIC);

	return 0;
}

static int lazy_init(struct __evl_cobalt_cond_desc *c)
{
	int ret = 0;

	pthread_mutex_lock(&__evl_cobalt_lazy_init_lock);

	if (get_magic(c) == __COBALT_STATIC_MAGIC)
		ret = create_cond(c, EVL_CLOCK_REALTIME,
				EVL_CLONE_PRIVATE, NULL);

	pthread_mutex_unlock(&__evl_cobalt_lazy_init_lock);

	return ret;
}

static int get_active(pthread_cond_t *cond, struct __evl_cobalt_cond_desc **cp)
{
	struct __evl_cobalt_cond_desc *c = to_evl(cond);
	int ret;

	switch (get_magic(c)) {
	case __COBALT_COND_ACTIVE_MAGIC:
		break;
	case __COBALT_STATIC_MAGIC:
		ret = lazy_init(c);
		if (ret)
			return ret;
		if (get_magic(c) != __COBALT_COND_ACTIVE_MAGIC)
			return -EINVAL;
		break;
	default:
		return -EINVAL;
	}

	*cp = c;

	return 0;
}

static int init_cond(pthread_cond_t *cond, const pthread_condattr_t *attr,
		const char *name, clockid_t clock_id)
{
	int pshared = PTHREAD_PROCESS_PRIVATE, clone_flags = EVL_CLONE_PRIVATE;
	struct __evl_cobalt_cond_desc *c = to_evl(cond);

	if (get_magic(c) == __COBALT_COND_ACTIVE_MAGIC)
		return EBUSY;

	if (attr)
		pthread_condattr_getpshared(attr, &pshared);

	switch (pshared) {
	case PTHREAD_PROCESS_PRIVATE:
		break;
	case PTHREAD_PROCESS_SHARED:
		clone_flags |= EVL_CLONE_SHAREABLE;
		break;
	default:
		return EINVAL;
	}

	if (!__evl_cobalt_valid_clock(clock_id))
		return EINVAL;

	return -create_cond(c, -clock_id, clone_flags, name);
}

COBALT_IMPL(int, pthread_cond_init,
	(pthread_cond_t *__restrict cond,
		const pthread_condattr_t *__restrict attr))
{
	clockid_t clock_id = CLOCK_REALTIME;

	if (attr)
		pthread_condattr_getclock(attr, &clock_id);

	return init_cond(cond, attr, NULL, clock_id);
}

int pthread_econd_init(pthread_cond_t *__restrict cond,
		const pthread_econdattr_t *__restrict eattr)
{
	if (eattr == NULL)
		return init_cond(cond, NULL, NULL, CLOCK_REALTIME);

	return init_cond(cond, &eattr->std, eattr->evl.name, eattr->evl.clock);
}

COBALT_IMPL(int, pthread_cond_destroy, (pthread_cond_t *cond))
{
	struct __evl_cobalt_cond_desc *c = to_evl(cond);
	struct evli_monitor gate;
	int ret;

	switch (get_magic(c)) {
	case __COBALT_STATIC_MAGIC:
		set_magic(c, __COBALT_DEAD_MAGIC);
		return 0;
	case __COBALT_COND_ACTIVE_MAGIC:
		break;
	default:
		return EINVAL;
	}

	ret = __evl_cobalt_init();
	if (ret)
		return -ret;

	if (evli_get_event_gate(&c->event, &gate))
		return EBUSY;

	if (c->creator == getpid() && close(c->efd))
		return errno;

	c->efd = -1;
	set_magic(c, __COBALT_DEAD_MAGIC);

	return 0;
}

struct unwait_data {
	struct evl_monitor_unwaitreq ureq;
	fundle_t fundle;
};

static void unwait_cond(void *data)
{
	struct unwait_data *unwait = data;
	int ret;

	do
		ret = oob_functl(unwait->fundle, EVL_MONIOC_UNWAIT,
				&unwait->ureq);
	while (ret && errno == EINTR);
}

static int do_wait(pthread_cond_t *cond, pthread_mutex_t *mutex,
		const struct timespec *timeout, __u32 clockfd)
{
	struct __evl_cobalt_mutex_desc *m = mutex_to_evl(mutex);
	struct __evl_cobalt_cond_desc *c;
	struct evl_monitor_waitreq req;
	struct unwait_data unwait;
	int ret;

	switch (__evl_cobalt_get_magic(&m->magic)) {
	case __COBALT_MUTEX_ACTIVE_MAGIC:
		break;
	case __COBALT_STATIC_MAGIC:
		return EPERM;
	default:
		return EINVAL;
	}

	ret = get_active(cond, &c);
	if (ret)
		return -ret;

	req.gatefun = evli_monitor_fundle(&m->gate);
	req.timeout_ptr = (__u64)(uintptr_t)timeout;
	req.clockfd = clockfd;
	req.value = 0;
	unwait.ureq.gatefun = req.gatefun;
	unwait.fundle = evli_monitor_fundle(&c->event);

	pthread_cleanup_push(unwait_cond, &unwait);
	ret = oob_functl(unwait.fundle, EVL_MONIOC_WAIT, &req);
	pthread_cleanup_pop(0);

	if (!ret)
		return 0;

	/*
	 * Grab the lock back before returning unless the condvar is
	 * stale or we never owned the lock to access it.
	 */
	ret = errno;
	if (ret != EIDRM && ret != EPERM)
		unwait_cond(&unwait);

	switch (ret) {
	case EINTR:
		return 0;	/* Spurious wakeup, ok. */
	case EBADFD:
		return EINVAL;	/* Lock mismatch. */
	default:
		return ret;
	}
}

COBALT_IMPL(int, pthread_cond_wait,
	(pthread_cond_t *__restrict cond, pthread_mutex_t *__restrict mutex))
{
	return do_wait(cond, mutex, NULL, EVL_MONITOR_OWNCLOCK);
}

COBALT_IMPL(int, pthread_cond_timedwait,
	(pthread_cond_t *__restrict cond, pthread_mutex_t *__restrict mutex,
		const struct timespec *__restrict abstime))
{
	if (abstime == NULL)
		return EINVAL;

	return do_wait(cond, mutex, abstime, EVL_MONITOR_OWNCLOCK);
}

COBALT_IMPL(int, pthread_cond_clockwait,
	(pthread_cond_t *__restrict cond, pthread_mutex_t *__restrict mutex,
		clockid_t clock_id, const struct timespec *__restrict abstime))
{
	if (abstime == NULL || !__evl_cobalt_valid_clock(clock_id))
		return EINVAL;

	return do_wait(cond, mutex, abstime, -clock_id);
}

static int notify_cond(pthread_cond_t *cond, bool broadcast)
{
	fundle_t self = evli_current(), fundle;
	struct __evl_cobalt_cond_desc *c;
	struct evli_monitor gate;
	unsigned long cmd;
	__s32 sigval = 0;
	int ret;

	ret = get_active(cond, &c);
	if (ret)
		return -ret;

	if (!evli_get_event_gate(&c->event, &gate))
		return 0;

	/*
	 * We may hold the lock or not when signaling. If we do, just
	 * mark the event as pending, releasing the lock will wake up
	 * waiter(s) as appropriate. If we don't, ask the core to
	 * perform the all-in-one lock->signal->waleup->unlock
	 * sequence atomically from kernel space.
	 */
	if (self != EVL_NO_HANDLE && evli_get_gate_owner(&gate) == self) {
		if (broadcast)
			evli_broadcast_event(&c->event);
		else
			evli_signal_event(&c->event);
		return 0;
	}

	fundle = evli_monitor_fundle(&c->event);
	cmd = broadcast ? EVL_MONIOC_BROADCAST : EVL_MONIOC_SIGNAL;

	do {
		if (evli_is_inband())
			ret = functl(fundle, cmd, &sigval);
		else
			ret = oob_functl(fundle, cmd, &sigval);
	} while (ret && errno == EINTR);

	return ret ? errno : 0;
}

COBALT_IMPL(int, pthread_cond_signal, (pthread_cond_t *cond))
{
	return notify_cond(cond, false);
}

COBALT_IMPL(int, pthread_cond_broadcast, (pthread_cond_t *cond))
{
	return notify_cond(cond, true);
}

int pthread_econdattr_init(pthread_econdattr_t *eattr)
{
	int ret;

	ret = pthread_condattr_init(&eattr->std);
	if (ret)
		return ret;

	eattr->evl.name = NULL;
	eattr->evl.clock = CLOCK_REALTIME;

	return 0;
}

int pthread_econdattr_destroy(pthread_econdattr_t *eattr)
{
	return pthread_condattr_destroy(&eattr->std);
}

int pthread_econdattr_setclock(pthread_econdattr_t *eattr, clockid_t clock_id)
{
	if (!__evl_cobalt_valid_clock(clock_id))
		return EINVAL;

	eattr->evl.clock = clock_id;
	/*
	 * Also set the clock in the standard attributes if the
	 * underlying *libc accepts it, so that both agree. In any
	 * case, pthread_econd_init() uses the EVL core setting.
	 */
	pthread_condattr_setclock(&eattr->std, clock_id);

	return 0;
}

int pthread_econdattr_getclock(const pthread_econdattr_t *__restrict eattr,
			clockid_t *__restrict clock_id)
{
	*clock_id = eattr->evl.clock;

	return 0;
}

int pthread_econdattr_setname(pthread_econdattr_t *eattr, const char *name)
{
	eattr->evl.name = name;

	return 0;
}

int pthread_econdattr_getname(const pthread_econdattr_t *__restrict eattr,
			const char **__restrict name)
{
	*name = eattr->evl.name;

	return 0;
}
