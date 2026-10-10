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
#include <evl/sem.h>
#include <cobalt/cond.h>
#include <cobalt/mutex.h>
#include "helpers.h"

#define NR_WAITERS	3

struct test_context {
	pthread_mutex_t lock;
	pthread_cond_t cond;
	int condition;
	int wakeups;
	struct evl_sem ready;
};

static struct test_context c;

static void *cond_waiter(void *arg)
{
	struct test_context *p = arg;
	int ret, tfd, n;

	__Tcall_assert(tfd, evl_attach_self("cond-broadcast-waiter:%d.%d",
					getpid(), gettid()));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&p->lock) == 0);

	for (n = 1; n <= 2; n++) {
		__Tcall_assert(ret, evl_put_sem(&p->ready));
		while (p->condition < n)
			__Texpr_assert(__EVL(pthread_cond_wait)(&p->cond,
								&p->lock) == 0);
		p->wakeups++;
	}

	__Texpr_assert(__EVL(pthread_mutex_unlock)(&p->lock) == 0);

	return NULL;
}

static void wait_ready(void)
{
	int ret, n;

	for (n = 0; n < NR_WAITERS; n++)
		__Tcall_assert(ret, evl_get_sem(&c.ready));
}

int main(int argc, char *argv[])
{
	pthread_t waiters[NR_WAITERS];
	int tfd, sfd, ret, n;
	char *name;

	__Tcall_assert(tfd, evl_attach_self("cond-broadcast:%d", getpid()));

	__Texpr_assert(__EVL(pthread_mutex_init)(&c.lock, NULL) == 0);
	__Texpr_assert(__EVL(pthread_cond_init)(&c.cond, NULL) == 0);
	/* Detect double-init. */
	__Texpr_assert(__EVL(pthread_cond_init)(&c.cond, NULL) == EBUSY);
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Tcall_assert(sfd, evl_new_sem(&c.ready, "%s", name));

	for (n = 0; n < NR_WAITERS; n++)
		new_thread(waiters + n, SCHED_FIFO, 1, cond_waiter, &c);

	wait_ready();
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	/* Waiters on a condvar prevent its deletion. */
	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == EBUSY);
	__Texpr_assert(c.wakeups == 0);
	/* First round: broadcast while holding the lock. */
	c.condition = 1;
	__Texpr_assert(__EVL(pthread_cond_broadcast)(&c.cond) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	wait_ready();
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	__Texpr_assert(c.wakeups == NR_WAITERS);
	/* Second round: broadcast after releasing the lock. */
	c.condition = 2;
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);
	__Texpr_assert(__EVL(pthread_cond_broadcast)(&c.cond) == 0);

	for (n = 0; n < NR_WAITERS; n++)
		__Texpr_assert(pthread_join(waiters[n], NULL) == 0);

	__Texpr_assert(c.wakeups == NR_WAITERS * 2);
	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == 0);
	/* Detect double-delete. */
	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == 0);
	__Tcall_assert(ret, evl_close_sem(&c.ready));

	return 0;
}
