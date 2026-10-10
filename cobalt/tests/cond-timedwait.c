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
#include <evl/sem.h>
#include <cobalt/cond.h>
#include <cobalt/mutex.h>
#include "helpers.h"

struct test_context {
	pthread_mutex_t lock;
	pthread_cond_t cond;
	int condition;
	struct evl_sem ready;
};

static pthread_mutex_t static_lock = PTHREAD_MUTEX_INITIALIZER;

static struct test_context c;

static void check_timeout(pthread_cond_t *cond, int clockfd)
{
	struct timespec now, timeout;
	int ret;

	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);

	__Tcall_assert(ret, evl_read_clock(clockfd, &now));
	timespec_add_ns(&timeout, &now, 10000000);
	__Texpr_assert(__EVL(pthread_cond_timedwait)(cond, &c.lock,
						&timeout) == ETIMEDOUT);
	/* We should own the lock again after timing out. */
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&c.lock) == EBUSY);

	/* A date in the past must timeout immediately. */
	timeout.tv_sec = 0;
	timeout.tv_nsec = 0;
	__Texpr_assert(__EVL(pthread_cond_timedwait)(cond, &c.lock,
						&timeout) == ETIMEDOUT);
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&c.lock) == EBUSY);

	/* A NULL timeout is invalid (not infinite). */
	__Texpr_assert(__EVL(pthread_cond_timedwait)(cond, &c.lock,
						NULL) == EINVAL);

	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);
}

static void *cond_waiter(void *arg)
{
	struct test_context *p = arg;
	struct timespec timeout;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("cond-timedwait-waiter:%d",
					getpid()));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&p->lock) == 0);
	__Tcall_assert(ret, evl_put_sem(&p->ready));
	__Tcall_assert(ret, evl_read_clock(EVL_CLOCK_REALTIME, &timeout));
	timeout.tv_sec += 10;

	while (!p->condition) {
		ret = __EVL(pthread_cond_timedwait)(&p->cond, &p->lock,
						&timeout);
		__Texpr_assert(ret == 0);
	}

	__Texpr_assert(__EVL(pthread_mutex_unlock)(&p->lock) == 0);

	return NULL;
}

int main(int argc, char *argv[])
{
	struct timespec timeout = { .tv_sec = 0, .tv_nsec = 0 };
	pthread_mutex_t other_lock = PTHREAD_MUTEX_INITIALIZER;
	pthread_cond_t mono_cond = PTHREAD_COND_INITIALIZER;
	pthread_econdattr_t eattr;
	const char *name, *rname;
	pthread_condattr_t attr;
	clockid_t clock_id;
	int tfd, sfd, ret;
	pthread_t waiter;

	__Tcall_assert(tfd, evl_attach_self("cond-timedwait:%d", getpid()));

	__Texpr_assert(__EVL(pthread_mutex_init)(&c.lock, NULL) == 0);
	__Texpr_assert(__EVL(pthread_cond_init)(&c.cond, NULL) == 0);
	check_timeout(&c.cond, EVL_CLOCK_REALTIME);

	/* Can't wait without holding the lock, you punk! */
	__Texpr_assert(__EVL(pthread_cond_timedwait)(&c.cond, &c.lock,
						&timeout) == EPERM);
	__Texpr_assert(__EVL(pthread_cond_wait)(&c.cond, &static_lock) == EPERM);

	/* Timeouts must follow the clock set in the attributes. */
	__Texpr_assert(pthread_condattr_init(&attr) == 0);
	__Texpr_assert(pthread_condattr_setclock(&attr, CLOCK_MONOTONIC) == 0);
	__Texpr_assert(__EVL(pthread_cond_init)(&mono_cond, &attr) == 0);
	__Texpr_assert(pthread_condattr_destroy(&attr) == 0);
	check_timeout(&mono_cond, EVL_CLOCK_MONOTONIC);
	__Texpr_assert(__EVL(pthread_cond_destroy)(&mono_cond) == 0);

	/* Same check than above with the EVL-specific attributes. */
	__Texpr_assert(pthread_econdattr_init(&eattr) == 0);
	__Texpr_assert(pthread_econdattr_getclock(&eattr, &clock_id) == 0);
	__Texpr_assert(clock_id == CLOCK_REALTIME);
	__Texpr_assert(pthread_econdattr_getname(&eattr, &rname) == 0);
	__Texpr_assert(rname == NULL);
	ret = pthread_econdattr_setclock(&eattr, CLOCK_PROCESS_CPUTIME_ID);
	__Texpr_assert(ret == EINVAL);
	ret = pthread_econdattr_setclock(&eattr, CLOCK_MONOTONIC);
	__Texpr_assert(ret == 0);
	__Texpr_assert(pthread_econdattr_getclock(&eattr, &clock_id) == 0);
	__Texpr_assert(clock_id == CLOCK_MONOTONIC);
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Texpr_assert(pthread_econdattr_setname(&eattr, name) == 0);
	__Texpr_assert(pthread_econdattr_getname(&eattr, &rname) == 0);
	__Texpr_assert(rname == name);
	__Texpr_assert(pthread_econd_init(&mono_cond, &eattr) == 0);
	__Texpr_assert(pthread_econdattr_destroy(&eattr) == 0);
	check_timeout(&mono_cond, EVL_CLOCK_MONOTONIC);
	__Texpr_assert(__EVL(pthread_cond_destroy)(&mono_cond) == 0);

	name = get_unique_name(EVL_MONITOR_DEV, 1);
	__Tcall_assert(sfd, evl_new_sem(&c.ready, "%s", name));
	new_thread(&waiter, SCHED_FIFO, 1, cond_waiter, &c);
	__Tcall_assert(ret, evl_get_sem(&c.ready));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	/* Can't delete a condvar while somebody waits on it. */
	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&other_lock) == 0);
	/* Guarding a condvar with a different lock is bad. */
	__Texpr_assert(__EVL(pthread_cond_timedwait)(&c.cond, &other_lock,
						&timeout) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&other_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&other_lock) == 0);

	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	c.condition = 1;
	__Texpr_assert(__EVL(pthread_cond_signal)(&c.cond) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);
	__Texpr_assert(pthread_join(waiter, NULL) == 0);

	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == 0);
	/* No use after deletion. */
	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == EINVAL);
	__Texpr_assert(__EVL(pthread_cond_timedwait)(&c.cond, &c.lock,
						&timeout) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == 0);
	__Tcall_assert(ret, evl_close_sem(&c.ready));

	return 0;
}
