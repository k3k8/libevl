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
#include <cobalt/time.h>
#include <cobalt/semaphore.h>
#include "helpers.h"

struct test_context {
	sem_t sem;
};

static void *sem_contend(void *arg)
{
	struct test_context *p = arg;
	struct timespec now, timeout;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("sem-timedwait-contend:%d",
					getpid()));
	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_REALTIME, &now));
	timespec_add_ns(&timeout, &now, 10000000);
	__Fcall_assert(ret, __EVL(sem_timedwait)(&p->sem, &timeout));
	__Texpr_assert(errno == ETIMEDOUT);

	/* Waiting until a past date times out immediately. */
	timeout.tv_sec = 0;
	timeout.tv_nsec = 0;
	__Fcall_assert(ret, __EVL(sem_timedwait)(&p->sem, &timeout));
	__Texpr_assert(errno == ETIMEDOUT);

	/* NULL as a timeout is wrong (and certainly does not mean 'infinite'). */
	__Fcall_assert(ret, __EVL(sem_timedwait)(&p->sem, NULL));
	__Texpr_assert(errno == EINVAL);

	return NULL;
}

int main(int argc, char *argv[])
{
	struct test_context c;
	pthread_t contender;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("sem-timedwait:%d", getpid()));

	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.sem, 0, 0));
	new_thread(&contender, SCHED_FIFO, 1, sem_contend, &c);

	pthread_join(contender, NULL);

	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.sem));

	return 0;
}
