/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2026 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <unistd.h>
#include <semaphore.h>
#include <evl/sys.h>
#include <evl/syscall.h>
#include <evl/clock.h>
#include <evl/monitor-abi.h>
#include <evl/intrinsics/sem.h>
#include <evl/intrinsics/thread.h>
#include <cobalt/semaphore.h>
#include "internal.h"

static inline struct __evl_cobalt_sem_desc *to_evl(sem_t *sem)
{
	return __evl_from_std(sem, struct __evl_cobalt_sem);
}

static inline unsigned int get_magic(struct __evl_cobalt_sem_desc *s)
{
	return __evl_cobalt_get_magic(&s->magic);
}

static inline void set_magic(struct __evl_cobalt_sem_desc *s,
			unsigned int magic)
{
	__evl_cobalt_set_magic(&s->magic, magic);
}

static inline int fail(int err)
{
	errno = err;

	return -1;
}

static int get_active(sem_t *sem, struct __evl_cobalt_sem_desc **sp)
{
	struct __evl_cobalt_sem_desc *s = to_evl(sem);

	if (get_magic(s) != __COBALT_SEM_ACTIVE_MAGIC)
		return fail(EINVAL);

	*sp = s;

	return 0;
}

static int blocking_functl(fundle_t fundle, unsigned long cmd, void *arg)
{
	int mode;

	if (evli_current() == EVL_NO_HANDLE)
		return fail(EPERM);

	mode = evli_current_mode();
	if ((mode & (EVL_T_WEAK|EVL_T_INBAND)) == (EVL_T_WEAK|EVL_T_INBAND))
		return functl(fundle, cmd, arg);

	return oob_functl(fundle, cmd, arg);
}

static int transparent_functl(fundle_t fundle, unsigned long cmd, void *arg)
{
	if (evli_is_inband())
		return functl(fundle, cmd, arg);

	return oob_functl(fundle, cmd, arg);
}

COBALT_IMPL(int, sem_init, (sem_t *sem, int pshared, unsigned int value))
{
	struct __evl_cobalt_sem_desc *s = to_evl(sem);
	int clone_flags = EVL_CLONE_PRIVATE, efd, ret;
	struct evl_monitor_attrs attrs;
	struct evl_element_ids eids;

	if (value > SEM_VALUE_MAX)
		return fail(EINVAL);

	if (get_magic(s) == __COBALT_SEM_ACTIVE_MAGIC)
		return fail(EBUSY);

	if (pshared)
		clone_flags |= EVL_CLONE_SHAREABLE;

	ret = __evl_cobalt_init();
	if (ret)
		return fail(-ret);

	attrs.type = EVL_MONITOR_EVENT;
	attrs.protocol = EVL_EVENT_COUNT;
	attrs.clockfd = EVL_CLOCK_REALTIME;
	attrs.initval = value;
	efd = evl_create_element(EVL_MONITOR_DEV, NULL, &attrs,
				clone_flags, &eids);
	if (efd < 0)
		return fail(-efd);

	evli_init_sem(&s->sem, eids.sstate_offset);
	s->efd = efd;
	s->creator = getpid();
	set_magic(s, __COBALT_SEM_ACTIVE_MAGIC);

	return 0;
}

COBALT_IMPL(int, sem_destroy, (sem_t *sem))
{
	struct __evl_cobalt_sem_desc *s;
	int ret;

	ret = get_active(sem, &s);
	if (ret)
		return ret;

	ret = __evl_cobalt_init();
	if (ret)
		return fail(-ret);

	if ((int)evli_monitor_value(&s->sem) < 0)
		return fail(EBUSY);

	if (s->creator == getpid() && close(s->efd))
		return -1;

	s->efd = -1;
	set_magic(s, __COBALT_DEAD_MAGIC);

	return 0;
}

COBALT_IMPL(int, sem_post, (sem_t *sem))
{
	struct __evl_cobalt_sem_desc *s;
	__s32 sigval;
	int ret;

	ret = get_active(sem, &s);
	if (ret)
		return ret;

	if ((int)evli_monitor_value(&s->sem) >= SEM_VALUE_MAX)
		return fail(EOVERFLOW);

	ret = evli_tryput_sem(&s->sem, &sigval);
	if (ret != -ENODATA)
		return ret ? fail(-ret) : 0;

	return transparent_functl(evli_monitor_fundle(&s->sem),
				EVL_MONIOC_SIGNAL, &sigval);
}

static int do_wait(sem_t *sem, const struct timespec *timeout, __u32 clockfd)
{
	struct __evl_cobalt_sem_desc *s;
	struct evl_monitor_waitreq req;
	int ret, mode;

	ret = get_active(sem, &s);
	if (ret)
		return ret;

	mode = evli_current_mode();
	if ((mode & (EVL_T_INBAND|EVL_T_WEAK)) == EVL_T_INBAND)
		goto slow_path;

	ret = evli_tryget_sem(&s->sem);
	if (ret != -EAGAIN)
		return ret ? fail(-ret) : 0;
slow_path:
	req.gatefun = EVL_NO_HANDLE;
	req.timeout_ptr = (__u64)(uintptr_t)timeout;
	req.clockfd = clockfd;
	req.value = 0;

	return blocking_functl(evli_monitor_fundle(&s->sem),
			EVL_MONIOC_WAIT, &req);
}

COBALT_IMPL(int, sem_wait, (sem_t *sem))
{
	return do_wait(sem, NULL, EVL_MONITOR_OWNCLOCK);
}

COBALT_IMPL(int, sem_timedwait,
	(sem_t *__restrict sem,
		const struct timespec *__restrict abs_timeout))
{
	if (abs_timeout == NULL)
		return fail(EINVAL);

	return do_wait(sem, abs_timeout, EVL_MONITOR_OWNCLOCK);
}

COBALT_IMPL(int, sem_clockwait,
	(sem_t *__restrict sem, clockid_t clock_id,
		const struct timespec *__restrict abs_timeout))
{
	if (abs_timeout == NULL || !__evl_cobalt_valid_clock(clock_id))
		return fail(EINVAL);

	return do_wait(sem, abs_timeout, -clock_id);
}

COBALT_IMPL(int, sem_trywait, (sem_t *sem))
{
	struct __evl_cobalt_sem_desc *s;
	int ret;

	ret = get_active(sem, &s);
	if (ret)
		return ret;

	ret = evli_tryget_sem(&s->sem);

	return ret ? fail(-ret) : 0;
}

COBALT_IMPL(int, sem_getvalue, (sem_t *__restrict sem, int *__restrict value))
{
	struct __evl_cobalt_sem_desc *s;
	int ret;

	ret = get_active(sem, &s);
	if (ret)
		return ret;

	ret = (int)evli_monitor_value(&s->sem);
	*value = ret < 0 ? 0 : ret;

	return 0;
}
