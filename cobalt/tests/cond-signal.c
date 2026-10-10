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

struct test_context {
	pthread_mutex_t lock;
	pthread_cond_t cond;
	int condition;
	struct evl_sem ready;
};

static struct test_context c = {
	.lock = PTHREAD_MUTEX_INITIALIZER,
	.cond = PTHREAD_COND_INITIALIZER,
};

static void *cond_waiter(void *arg)
{
	struct test_context *p = arg;
	int ret, tfd, n;

	__Tcall_assert(tfd, evl_attach_self("cond-signal-waiter:%d",
					getpid()));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&p->lock) == 0);

	for (n = 1; n <= 2; n++) {
		__Tcall_assert(ret, evl_put_sem(&p->ready));
		while (p->condition < n)
			__Texpr_assert(__EVL(pthread_cond_wait)(&p->cond,
								&p->lock) == 0);
	}

	__Texpr_assert(__EVL(pthread_mutex_unlock)(&p->lock) == 0);

	return NULL;
}

int main(int argc, char *argv[])
{
	pthread_t waiter;
	int tfd, sfd, ret;
	char *name;

	__Tcall_assert(tfd, evl_attach_self("cond-signal:%d", getpid()));

	/*
	 * Check that a statically initialized condvar can be notified
	 * before anyone waits on it. Holding the lock or not might
	 * change the picture, so test both cases.
	 */
	__Texpr_assert(__EVL(pthread_cond_signal)(&c.cond) == 0);
	__Texpr_assert(__EVL(pthread_cond_broadcast)(&c.cond) == 0);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	__Texpr_assert(__EVL(pthread_cond_signal)(&c.cond) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Tcall_assert(sfd, evl_new_sem(&c.ready, "%s", name));
	new_thread(&waiter, SCHED_FIFO, 1, cond_waiter, &c);

	__Tcall_assert(ret, evl_get_sem(&c.ready));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	/* Wake up the waiter with the lock held... */
	c.condition = 1;
	__Texpr_assert(__EVL(pthread_cond_signal)(&c.cond) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	__Tcall_assert(ret, evl_get_sem(&c.ready));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	/* ...then once more after releasing it. */
	c.condition = 2;
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);
	__Texpr_assert(__EVL(pthread_cond_signal)(&c.cond) == 0);

	__Texpr_assert(pthread_join(waiter, NULL) == 0);

	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == 0);
	/* Can't use a destroyed condvar. */
	__Texpr_assert(__EVL(pthread_cond_signal)(&c.cond) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == 0);
	__Tcall_assert(ret, evl_close_sem(&c.ready));

	return 0;
}
