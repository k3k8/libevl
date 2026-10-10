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
#include <evl/sem.h>
#include <cobalt/cond.h>
#include <cobalt/mutex.h>
#include "helpers.h"

struct test_context {
	struct timespec deadline;
	pthread_mutex_t lock;
	pthread_cond_t cond;
	int condition;
	struct evl_sem ready;
};

static struct test_context c;

static void *cond_waiter(void *arg)
{
	struct test_context *p = arg;
	int ret, tfd, n;

	__Tcall_assert(tfd, evl_attach_self("cond-notify-inband-waiter:%d",
					getpid()));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&p->lock) == 0);

	for (n = 1; n <= 2; n++) {
		__Tcall_assert(ret, evl_put_sem(&p->ready));
		while (p->condition < n) {
			ret = __EVL(pthread_cond_timedwait)(&p->cond, &p->lock,
							&p->deadline);
			__Texpr_assert(ret == 0);
		}
	}

	__Texpr_assert(__EVL(pthread_mutex_unlock)(&p->lock) == 0);

	return NULL;
}

/*
 * The notifiers are plain threads not attached to the core, which
 * should still be able to wake up the waiter.
 */
static void *inband_signal(void *arg)
{
	struct test_context *p = arg;

	__Texpr_assert(__EVL(pthread_cond_signal)(&p->cond) == 0);

	return NULL;
}

static void *inband_broadcast(void *arg)
{
	struct test_context *p = arg;

	__Texpr_assert(__EVL(pthread_cond_broadcast)(&p->cond) == 0);

	return NULL;
}

int main(int argc, char *argv[])
{
	pthread_t waiter, notifier;
	int tfd, sfd, ret;
	char *name;

	__Tcall_assert(tfd, evl_attach_self("cond-notify-inband:%d", getpid()));
	/* We create a thread while holding the lock, disable WOLI for this. */
	__Tcall_assert(ret, evl_clear_thread_mode(tfd, EVL_T_WOLI, NULL));

	__Tcall_assert(ret, evl_read_clock(EVL_CLOCK_REALTIME, &c.deadline));
	c.deadline.tv_sec += 10;
	__Texpr_assert(__EVL(pthread_mutex_init)(&c.lock, NULL) == 0);
	__Texpr_assert(__EVL(pthread_cond_init)(&c.cond, NULL) == 0);
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Tcall_assert(sfd, evl_create_sem(&c.ready, EVL_CLOCK_REALTIME, 0,
					EVL_CLONE_PRIVATE, "%s", name));
	new_thread(&waiter, SCHED_FIFO, 1, cond_waiter, &c);

	__Tcall_assert(ret, evl_timedget_sem(&c.ready, &c.deadline));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	/* Step 1: signal from in-band, with the lock released. */
	c.condition = 1;
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);
	__Texpr_assert(pthread_create(&notifier, NULL, inband_signal, &c) == 0);
	__Texpr_assert(pthread_join(notifier, NULL) == 0);

	__Tcall_assert(ret, evl_timedget_sem(&c.ready, &c.deadline));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	/* Step 2: broadcast from in-band, while we hold the lock. */
	c.condition = 2;
	__Texpr_assert(pthread_create(&notifier, NULL,
				inband_broadcast, &c) == 0);
	__Texpr_assert(pthread_join(notifier, NULL) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	__Texpr_assert(pthread_join(waiter, NULL) == 0);

	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == 0);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == 0);
	__Tcall_assert(ret, evl_close_sem(&c.ready));

	return 0;
}
