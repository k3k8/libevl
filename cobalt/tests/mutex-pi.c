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
#include <cobalt/mutex.h>
#include "helpers.h"

#define LOW_PRIO	1
#define HIGH_PRIO	2

#define MAX_POLLS	5000

struct test_context {
	pthread_mutex_t lock;
	struct evl_sem start;
	int protocol;
};

static struct test_context c;

static bool check_priority(int tfd, int prio)
{
	struct evl_thread_state statebuf;
	int ret;

	__Tcall_assert(ret, evl_get_state(tfd, &statebuf));

	return statebuf.eattrs.sched_policy == SCHED_FIFO &&
		statebuf.eattrs.sched_priority == prio;
}

static void *pi_contend(void *arg)
{
	struct test_context *p = arg;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("mutex-pi-contend:%d.%d",
					getpid(), p->protocol));
	__Tcall_assert(ret, evl_put_sem(&p->start));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&p->lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&p->lock) == 0);

	return NULL;
}

static void check_boost(int tfd, int protocol)
{
	pthread_mutexattr_t attr;
	pthread_t contender;
	int ret, n;

	__Texpr_assert(pthread_mutexattr_init(&attr) == 0);
	__Texpr_assert(pthread_mutexattr_setprotocol(&attr, protocol) == 0);
	__Texpr_assert(__EVL(pthread_mutex_init)(&c.lock, &attr) == 0);
	__Texpr_assert(pthread_mutexattr_destroy(&attr) == 0);

	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	c.protocol = protocol;
	new_thread(&contender, SCHED_FIFO, HIGH_PRIO, pi_contend, &c);
	__Tcall_assert(ret, evl_get_sem(&c.start));

	for (n = 0; n < MAX_POLLS && !check_priority(tfd, HIGH_PRIO); n++)
		__Tcall_assert(ret, evl_usleep(1000));

	__Texpr_assert(check_priority(tfd, HIGH_PRIO));
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);
	__Texpr_assert(check_priority(tfd, LOW_PRIO));
	__Texpr_assert(pthread_join(contender, NULL) == 0);

	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == 0);
}

int main(int argc, char *argv[])
{
	struct sched_param param;
	int tfd, sfd, ret;
	char *name;

	param.sched_priority = LOW_PRIO;
	__Texpr_assert(pthread_setschedparam(pthread_self(),
					SCHED_FIFO, &param) == 0);

	__Tcall_assert(tfd, evl_attach_self("mutex-pi:%d", getpid()));
	/* Creating the contender with the lock held is intended. */
	__Tcall_assert(ret, evl_clear_thread_mode(tfd, EVL_T_WOLI, NULL));
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Tcall_assert(sfd, evl_new_sem(&c.start, "%s", name));

	/*
	 * PTHREAD_PRIO_INHERIT is implicit, PTHREAD_PRIO_NONE should
	 * boost the owner as well.
	 */
	check_boost(tfd, PTHREAD_PRIO_INHERIT);
	check_boost(tfd, PTHREAD_PRIO_NONE);

	__Tcall_assert(ret, evl_close_sem(&c.start));

	return 0;
}
