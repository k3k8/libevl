/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <time.h>
#include <stdbool.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <evl/thread.h>
#include <evl/clock.h>
#include <evl/mutex.h>
#include <cobalt/mutex.h>
#include "helpers.h"

struct test_context {
	pthread_mutex_t lock;
	int clockfd;
};

static struct test_context c;

static void *mutex_contend(void *arg)
{
	struct timespec now, timeout;
	struct test_context *p = arg;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("mutex-timedlock-contend:%d.%d",
					getpid(), p->clockfd));

	/* We should timeout after a valid timed wait. */
	__Tcall_assert(ret, evl_read_clock(p->clockfd, &now));
	timespec_add_ns(&timeout, &now, 10000000);
	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&p->lock,
						&timeout) == ETIMEDOUT);

	/* We should timeout immediately on a date in the past. */
	timeout.tv_sec = 0;
	timeout.tv_nsec = 0;
	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&p->lock,
						&timeout) == ETIMEDOUT);

	/* Since we are expected to block, this call validates the timeout... */
	timeout.tv_nsec = ONE_BILLION;
	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&p->lock,
						&timeout) == EINVAL);

	/* and this one is definitely wrong. */
	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&p->lock,
						NULL) == EINVAL);

	return NULL;
}

static void check_timedlock(void)
{
	struct timespec timeout = { .tv_sec = 0, .tv_nsec = 0 };
	pthread_t contender;

	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	new_thread(&contender, SCHED_FIFO, 1, mutex_contend, &c);
	__Texpr_assert(pthread_join(contender, NULL) == 0);
	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&c.lock,
						&timeout) == EDEADLK);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&c.lock, &timeout) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	/* Mutex is unlocked, so an invalid timeout must go unnoticed. */
	timeout.tv_nsec = ONE_BILLION;
	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&c.lock, &timeout) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&c.lock, NULL) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == 0);
}

int main(int argc, char *argv[])
{
	pthread_emutexattr_t eattr;
	const char *name, *rname;
	clockid_t clock_id;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("mutex-timedlock:%d", getpid()));
	/* check_timedlock() starts the contender with the lock held. */
	__Tcall_assert(ret, evl_clear_thread_mode(tfd, EVL_T_WOLI, NULL));

	c.clockfd = EVL_CLOCK_REALTIME;
	__Texpr_assert(__EVL(pthread_mutex_init)(&c.lock, NULL) == 0);
	check_timedlock();

	/* Same checks, this time on a mutex timed by CLOCK_MONOTONIC. */
	__Texpr_assert(pthread_emutexattr_init(&eattr) == 0);
	__Texpr_assert(pthread_emutexattr_getclock(&eattr, &clock_id) == 0);
	__Texpr_assert(clock_id == CLOCK_REALTIME);
	__Texpr_assert(pthread_emutexattr_getname(&eattr, &rname) == 0);
	__Texpr_assert(rname == NULL);
	ret = pthread_emutexattr_setclock(&eattr, CLOCK_PROCESS_CPUTIME_ID);
	__Texpr_assert(ret == EINVAL);
	ret = pthread_emutexattr_setclock(&eattr, CLOCK_MONOTONIC);
	__Texpr_assert(ret == 0);
	__Texpr_assert(pthread_emutexattr_getclock(&eattr, &clock_id) == 0);
	__Texpr_assert(clock_id == CLOCK_MONOTONIC);
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Texpr_assert(pthread_emutexattr_setname(&eattr, name) == 0);
	__Texpr_assert(pthread_emutexattr_getname(&eattr, &rname) == 0);
	__Texpr_assert(rname == name);

	c.clockfd = EVL_CLOCK_MONOTONIC;
	__Texpr_assert(pthread_emutex_init(&c.lock, &eattr) == 0);
	__Texpr_assert(pthread_emutexattr_destroy(&eattr) == 0);
	check_timedlock();

	return 0;
}
