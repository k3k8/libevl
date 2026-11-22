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
#include <cobalt/cond.h>
#include <cobalt/mutex.h>
#include <cobalt/semaphore.h>
#include "helpers.h"

#define WAIT_NS  10000000	/* 10ms wait to run into a timeout */

struct test_context {
	pthread_mutex_t lock;
	pthread_cond_t cond;
	sem_t sem;
};

static struct test_context c;

static void get_timeout(struct timespec *timeout, struct timespec *start)
{
	int ret;

	__Tcall_assert(ret, evl_read_clock(EVL_CLOCK_MONOTONIC, start));
	timespec_add_ns(timeout, start, WAIT_NS);
}

static void check_elapsed(const struct timespec *start)
{
	struct timespec now;
	int ret;

	/* We should have waited at least WAIT_NS each time. */
	__Tcall_assert(ret, evl_read_clock(EVL_CLOCK_MONOTONIC, &now));
	__Texpr_assert(timespec_sub_ns(&now, start) >= WAIT_NS);
}

static void *mutex_contend(void *arg)
{
	struct timespec start, timeout;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("clockwait-contend:%d", getpid()));
	get_timeout(&timeout, &start);
	ret = __EVL(pthread_mutex_clocklock)(&c.lock, CLOCK_MONOTONIC,
					&timeout);
	__Texpr_assert(ret == ETIMEDOUT);
	check_elapsed(&start);

	return NULL;
}

int main(int argc, char *argv[])
{
	struct timespec start, timeout;
	pthread_t contender;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("clockwait:%d", getpid()));
	/* The contender runs while we hold the lock. */
	__Tcall_assert(ret, evl_clear_thread_mode(tfd, EVL_T_WOLI, NULL));

	__Texpr_assert(__EVL(pthread_mutex_init)(&c.lock, NULL) == 0);
	__Texpr_assert(__EVL(pthread_cond_init)(&c.cond, NULL) == 0);
	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.sem, 0, 0));

	/* This checks pthread_mutex_clocklock() in the contender. */
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	new_thread(&contender, SCHED_FIFO, 1, mutex_contend, NULL);
	__Texpr_assert(pthread_join(contender, NULL) == 0);

	get_timeout(&timeout, &start);
	ret = __EVL(pthread_cond_clockwait)(&c.cond, &c.lock,
					CLOCK_MONOTONIC, &timeout);
	__Texpr_assert(ret == ETIMEDOUT);
	check_elapsed(&start);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);

	get_timeout(&timeout, &start);
	__Fcall_assert(ret, __EVL(sem_clockwait)(&c.sem, CLOCK_MONOTONIC,
							&timeout));
	__Texpr_assert(errno == ETIMEDOUT);
	check_elapsed(&start);

	/* Make sure we don't accept unsupported clocks. */
	ret = __EVL(pthread_mutex_clocklock)(&c.lock,
					CLOCK_PROCESS_CPUTIME_ID, &timeout);
	__Texpr_assert(ret == EINVAL);
	ret = __EVL(pthread_cond_clockwait)(&c.cond, &c.lock,
					CLOCK_PROCESS_CPUTIME_ID, &timeout);
	__Texpr_assert(ret == EINVAL);
	__Fcall_assert(ret, __EVL(sem_clockwait)(&c.sem,
					CLOCK_PROCESS_CPUTIME_ID, &timeout));
	__Texpr_assert(errno == EINVAL);

	/* All good, check for proper deletion then we are done. */
	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.sem));
	__Texpr_assert(__EVL(pthread_cond_destroy)(&c.cond) == 0);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == 0);

	return 0;
}
