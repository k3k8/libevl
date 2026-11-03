/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright (C) 2024 Philippe Gerum  <rpm@xenomai.org>
 */

#ifndef _EVL_COBALT_INTERNAL_H
#define _EVL_COBALT_INTERNAL_H

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/types.h>
#include <time.h>
#include <evl/compiler.h>
#include <evl/atomic.h>
#include <evl/intrinsics/gate.h>
#include <evl/intrinsics/event.h>
#include <evl/intrinsics/sem.h>
#include <evl/intrinsics/thread.h>

#define __COBALT_STATIC_MAGIC		0
#define __COBALT_DEAD_MAGIC		0xc0ba17de
#define __COBALT_MUTEX_ACTIVE_MAGIC	0xc0ba17ab
#define __COBALT_COND_ACTIVE_MAGIC	0xc0ba17c0
#define __COBALT_SEM_ACTIVE_MAGIC	0xc0ba175e

/*
 * We reach the core elements by fundle with [oob_]functl(). So
 * process-shared objects work from any process which maps them. The
 * file descriptor is only valid in the creator, which closes it on
 * deletion.
 */
struct __evl_cobalt_mutex {
	union {
		struct __evl_cobalt_mutex_desc {
			uatomic_t magic;
			struct evli_monitor gate;
			int efd;
			pid_t creator;
		} evl;
		pthread_mutex_t std;
	};
};

struct __evl_cobalt_cond {
	union {
		struct __evl_cobalt_cond_desc {
			uatomic_t magic;
			struct evli_monitor event;
			int efd;
			pid_t creator;
		} evl;
		pthread_cond_t std;
	};
};

struct __evl_cobalt_sem {
	union {
		struct __evl_cobalt_sem_desc {
			uatomic_t magic;
			struct evli_monitor sem;
			int efd;
			pid_t creator;
		} evl;
		sem_t std;
	};
};

_Static_assert(sizeof(struct __evl_cobalt_mutex_desc) <=
	sizeof(pthread_mutex_t),
	"cobalt mutex descriptor does not fit into pthread_mutex_t");
_Static_assert(sizeof(struct __evl_cobalt_cond_desc) <=
	sizeof(pthread_cond_t),
	"cobalt cond descriptor does not fit into pthread_cond_t");
_Static_assert(sizeof(struct __evl_cobalt_sem_desc) <= sizeof(sem_t),
	"cobalt sem descriptor does not fit into sem_t");

#define __evl_from_std(__ptr, __type)	\
	(&container_of(__ptr, __type, std)->evl)

static inline unsigned int __evl_cobalt_get_magic(uatomic_t *magic)
{
	return atomic_read(magic);
}

static inline void __evl_cobalt_set_magic(uatomic_t *magic,
					unsigned int value)
{
	atomic_set(magic, value);
}

static inline bool __evl_cobalt_valid_clock(clockid_t clock_id)
{
	switch (clock_id) {
	case CLOCK_REALTIME:
	case CLOCK_MONOTONIC:
	case CLOCK_MONOTONIC_RAW:
		return true;
	default:
		return false;
	}
}

extern pthread_mutex_t __evl_cobalt_lazy_init_lock;

static inline int __evl_cobalt_timer_fd(timer_t timerid)
{
	return (int)(intptr_t)timerid;
}

static inline timer_t __evl_cobalt_timer_id(int efd)
{
	return (timer_t)(intptr_t)efd;
}

int __evl_cobalt_init(void);

fundle_t __evl_cobalt_lookup_thread(pthread_t ptid);

fundle_t __evl_cobalt_lookup_tid(pid_t tid);

int __evl_cobalt_std_policy(const struct evl_sched_attrs *attrs,
			struct sched_param *param);

static inline int __evl_cobalt_thread_error(int ret)
{
	return ret == -ESTALE ? ESRCH : -ret;
}

#endif /* _EVL_COBALT_INTERNAL_H */
