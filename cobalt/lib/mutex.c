/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2024 Philippe Gerum  <rpm@xenomai.org>
 */

#include <errno.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <evl/sys.h>
#include <evl/syscall.h>
#include <evl/clock.h>
#include <evl/monitor-abi.h>
#include <evl/intrinsics/gate.h>
#include <evl/intrinsics/thread.h>
#include <cobalt/mutex.h>
#include "internal.h"

static inline struct __evl_cobalt_mutex_desc *to_evl(pthread_mutex_t *mutex)
{
	return __evl_from_std(mutex, struct __evl_cobalt_mutex);
}

static inline unsigned int get_magic(struct __evl_cobalt_mutex_desc *m)
{
	return __evl_cobalt_get_magic(&m->magic);
}

static inline void set_magic(struct __evl_cobalt_mutex_desc *m,
			unsigned int magic)
{
	/*
	 * CAUTION: release store required here, other threads read
	 * the magic locklessly, and they must see a complete
	 * descriptor.
	 */
	__evl_cobalt_set_magic(&m->magic, magic);
}

static int create_mutex(struct __evl_cobalt_mutex_desc *m, int clockfd,
			unsigned int ceiling, bool recursive,
			int clone_flags, const char *name)
{
	struct evl_monitor_attrs attrs;
	struct evl_element_ids eids;
	int efd, ret;

	ret = __evl_cobalt_init();
	if (ret)
		return ret;

	attrs.type = EVL_MONITOR_GATE;
	attrs.protocol = ceiling ? EVL_GATE_PP : EVL_GATE_PI;
	attrs.clockfd = clockfd;
	attrs.ceiling = ceiling;
	attrs.recursive = recursive;
	efd = evl_create_element(EVL_MONITOR_DEV, name, &attrs,
				clone_flags, &eids);
	if (efd < 0)
		return efd;

	evli_init_gate(&m->gate, eids.sstate_offset);
	m->efd = efd;
	m->creator = getpid();

	set_magic(m, __COBALT_MUTEX_ACTIVE_MAGIC);

	return 0;
}

static bool is_static_recursive(const struct __evl_cobalt_mutex_desc *m)
{
#ifdef PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP
	static const pthread_mutex_t init = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;

	return !memcmp(m, &init, sizeof(init));
#else
	return false;
#endif
}

static int lazy_init(struct __evl_cobalt_mutex_desc *m)
{
	int ret = 0;

	pthread_mutex_lock(&__evl_cobalt_lazy_init_lock);

	if (get_magic(m) == __COBALT_STATIC_MAGIC)
		ret = create_mutex(m, EVL_CLOCK_REALTIME, 0,
				is_static_recursive(m),
				EVL_CLONE_PRIVATE, NULL);

	pthread_mutex_unlock(&__evl_cobalt_lazy_init_lock);

	return ret;
}

static int get_active(pthread_mutex_t *mutex,
		struct __evl_cobalt_mutex_desc **mp)
{
	struct __evl_cobalt_mutex_desc *m = to_evl(mutex);
	int ret;

	switch (get_magic(m)) {
	case __COBALT_MUTEX_ACTIVE_MAGIC:
		break;
	case __COBALT_STATIC_MAGIC:
		ret = lazy_init(m);
		if (ret)
			return ret;
		if (get_magic(m) != __COBALT_MUTEX_ACTIVE_MAGIC)
			return -EINVAL;
		break;
	default:
		return -EINVAL;
	}

	*mp = m;

	return 0;
}

static int init_mutex(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr,
		const char *name, clockid_t clock_id)
{
	int type = PTHREAD_MUTEX_DEFAULT, protocol = PTHREAD_PRIO_INHERIT,
		pshared = PTHREAD_PROCESS_PRIVATE, ceiling = 0,
		clone_flags = EVL_CLONE_PRIVATE;
	struct __evl_cobalt_mutex_desc *m = to_evl(mutex);
	bool recursive = false;

	if (get_magic(m) == __COBALT_MUTEX_ACTIVE_MAGIC)
		return EBUSY;

	if (attr) {
		pthread_mutexattr_gettype(attr, &type);
		pthread_mutexattr_getprotocol(attr, &protocol);
		pthread_mutexattr_getpshared(attr, &pshared);
		pthread_mutexattr_getprioceiling(attr, &ceiling);
	}

	if (type == PTHREAD_MUTEX_RECURSIVE)
		recursive = true;
	else if (type != PTHREAD_MUTEX_NORMAL &&
		type != PTHREAD_MUTEX_ERRORCHECK &&
		type != PTHREAD_MUTEX_DEFAULT)
		return EINVAL;

	switch (protocol) {
	case PTHREAD_PRIO_NONE:
	case PTHREAD_PRIO_INHERIT:
		ceiling = 0;
		break;
	case PTHREAD_PRIO_PROTECT:
		if (ceiling <= 0)
			return EINVAL;
		break;
	default:
		return EINVAL;
	}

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

	return -create_mutex(m, -clock_id, ceiling, recursive,
			clone_flags, name);
}

COBALT_IMPL(int, pthread_mutex_init,
	(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr))
{
	return init_mutex(mutex, attr, NULL, CLOCK_REALTIME);
}

int pthread_emutex_init(pthread_mutex_t *mutex,
			const pthread_emutexattr_t *eattr)
{
	if (eattr == NULL)
		return init_mutex(mutex, NULL, NULL, CLOCK_REALTIME);

	return init_mutex(mutex, &eattr->std, eattr->evl.name, eattr->evl.clock);
}

COBALT_IMPL(int, pthread_mutex_destroy, (pthread_mutex_t *mutex))
{
	struct __evl_cobalt_mutex_desc *m = to_evl(mutex);
	int ret;

	switch (get_magic(m)) {
	case __COBALT_STATIC_MAGIC:
		set_magic(m, __COBALT_DEAD_MAGIC);
		return 0;
	case __COBALT_MUTEX_ACTIVE_MAGIC:
		break;
	default:
		return EINVAL;
	}

	ret = __evl_cobalt_init();
	if (ret)
		return -ret;

	if (evli_get_gate_owner(&m->gate) != EVL_NO_HANDLE)
		return EBUSY;

	if (m->creator == getpid() && close(m->efd))
		return errno;

	m->efd = -1;
	set_magic(m, __COBALT_DEAD_MAGIC);

	return 0;
}

static int do_lock(pthread_mutex_t *mutex, const struct timespec *timeout,
		__u32 clockfd)
{
	struct __evl_cobalt_mutex_desc *m;
	struct evl_monitor_lockreq req;
	int ret;

	ret = get_active(mutex, &m);
	if (ret)
		return -ret;

	ret = evli_trylock_gate(&m->gate);
	if (ret != -ENODATA)
		return -ret;

	req.timeout_ptr = (__u64)(uintptr_t)timeout;
	req.clockfd = clockfd;

	do
		ret = oob_functl(evli_monitor_fundle(&m->gate),
				EVL_MONIOC_ENTER, &req);
	while (ret && errno == EINTR);

	return ret ? errno : 0;
}

COBALT_IMPL(int, pthread_mutex_lock, (pthread_mutex_t *mutex))
{
	return do_lock(mutex, NULL, EVL_MONITOR_OWNCLOCK);
}

COBALT_IMPL(int, pthread_mutex_timedlock,
	(pthread_mutex_t *__restrict mutex,
		const struct timespec *__restrict to))
{
	if (to == NULL)
		return EINVAL;

	return do_lock(mutex, to, EVL_MONITOR_OWNCLOCK);
}

COBALT_IMPL(int, pthread_mutex_clocklock,
	(pthread_mutex_t *__restrict mutex, clockid_t clock_id,
		const struct timespec *__restrict to))
{
	if (to == NULL || !__evl_cobalt_valid_clock(clock_id))
		return EINVAL;

	return do_lock(mutex, to, -clock_id);
}

COBALT_IMPL(int, pthread_mutex_trylock, (pthread_mutex_t *mutex))
{
	struct __evl_cobalt_mutex_desc *m;
	int ret;

	ret = get_active(mutex, &m);
	if (ret)
		return -ret;

	ret = evli_trylock_gate(&m->gate);
	if (ret != -ENODATA)
		return ret == -EDEADLK ? EBUSY : -ret;

	do
		ret = oob_functl(evli_monitor_fundle(&m->gate),
				EVL_MONIOC_TRYENTER);
	while (ret && errno == EINTR);

	return ret ? errno : 0;
}

COBALT_IMPL(int, pthread_mutex_unlock, (pthread_mutex_t *mutex))
{
	struct __evl_cobalt_mutex_desc *m = to_evl(mutex);
	int ret;

	switch (get_magic(m)) {
	case __COBALT_MUTEX_ACTIVE_MAGIC:
		break;
	case __COBALT_STATIC_MAGIC:
		return EPERM;
	default:
		return EINVAL;
	}

	if (evli_current() == EVL_NO_HANDLE)
		return EPERM;

	ret = evli_tryunlock_gate(&m->gate);
	if (ret != -ENODATA)
		return -ret;

	ret = oob_functl(evli_monitor_fundle(&m->gate), EVL_MONIOC_EXIT);

	return ret ? errno : 0;
}

COBALT_IMPL(int, pthread_mutex_setprioceiling,
	(pthread_mutex_t *__restrict mutex, int prioceiling,
		int *__restrict old_ceiling))
{
	struct __evl_cobalt_mutex_desc *m = to_evl(mutex);
	bool locked = true;
	int ret, old;

	if (get_magic(m) != __COBALT_MUTEX_ACTIVE_MAGIC)
		return EINVAL;

	ret = __evl_cobalt_init();
	if (ret)
		return -ret;

	if (evli_get_gate_protocol(&m->gate) != EVL_GATE_PP)
		return EINVAL;

	if (prioceiling <= 0)
		return EINVAL;

	ret = do_lock(mutex, NULL, EVL_MONITOR_OWNCLOCK);
	if (ret == EDEADLK)
		locked = false;
	else if (ret)
		return ret;

	old = evli_get_gate_ceiling(&m->gate);
	ret = evli_set_gate_ceiling(&m->gate, prioceiling, NULL);

	if (locked)
		__COBALT(pthread_mutex_unlock)(mutex);

	if (ret)
		return -ret;

	if (old_ceiling)
		*old_ceiling = old;

	return 0;
}

COBALT_IMPL(int, pthread_mutex_getprioceiling,
	(pthread_mutex_t *__restrict mutex, int *__restrict old_ceiling))
{
	struct __evl_cobalt_mutex_desc *m = to_evl(mutex);
	int ret;

	if (get_magic(m) != __COBALT_MUTEX_ACTIVE_MAGIC)
		return EINVAL;

	ret = __evl_cobalt_init();
	if (ret)
		return -ret;

	if (evli_get_gate_protocol(&m->gate) != EVL_GATE_PP)
		return EINVAL;

	*old_ceiling = evli_get_gate_ceiling(&m->gate);

	return 0;
}

int pthread_emutexattr_init(pthread_emutexattr_t *eattr)
{
	int ret;

	ret = pthread_mutexattr_init(&eattr->std);
	if (ret)
		return ret;

	eattr->evl.name = NULL;
	eattr->evl.clock = CLOCK_REALTIME;

	return 0;
}

int pthread_emutexattr_destroy(pthread_emutexattr_t *eattr)
{
	return pthread_mutexattr_destroy(&eattr->std);
}

int pthread_emutexattr_setclock(pthread_emutexattr_t *eattr, clockid_t clock_id)
{
	if (!__evl_cobalt_valid_clock(clock_id))
		return EINVAL;

	eattr->evl.clock = clock_id;

	return 0;
}

int pthread_emutexattr_getclock(const pthread_emutexattr_t *__restrict eattr,
				clockid_t *__restrict clock_id)
{
	*clock_id = eattr->evl.clock;

	return 0;
}

int pthread_emutexattr_setname(pthread_emutexattr_t *eattr, const char *name)
{
	eattr->evl.name = name;

	return 0;
}

int pthread_emutexattr_getname(const pthread_emutexattr_t *__restrict eattr,
			const char **__restrict name)
{
	*name = eattr->evl.name;

	return 0;
}
