/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <time.h>
#include <stdbool.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <sched.h>
#include <evl/thread.h>
#include <evl/clock.h>
#include <cobalt/mutex.h>
#include "helpers.h"

#define LOW_PRIO	1
#define MEDIUM_PRIO	2
#define HIGH_PRIO	3

static bool check_priority(int tfd, int prio)
{
	struct evl_thread_state statebuf;
	int ret;

	__Tcall_assert(ret, evl_get_state(tfd, &statebuf));

	return statebuf.eattrs.sched_policy == SCHED_FIFO &&
		statebuf.eattrs.sched_priority == prio;
}

static void check_ceiling(int tfd, pthread_mutex_t *lock, int prio)
{
	int ret;

	__Texpr_assert(__EVL(pthread_mutex_lock)(lock) == 0);
	/* The core boosts lazily, sleeping should commit the ceiling. */
	__Tcall_assert(ret, evl_usleep(1000));
	__Texpr_assert(check_priority(tfd, prio));
	__Texpr_assert(__EVL(pthread_mutex_unlock)(lock) == 0);
	__Texpr_assert(check_priority(tfd, LOW_PRIO));
}

int main(int argc, char *argv[])
{
	pthread_mutex_t pp_lock = PTHREAD_MUTEX_INITIALIZER;
	pthread_mutex_t pi_lock = PTHREAD_MUTEX_INITIALIZER;
	struct sched_param param;
	pthread_mutexattr_t attr;
	int tfd, ret, ceiling;

	param.sched_priority = LOW_PRIO;
	__Texpr_assert(pthread_setschedparam(pthread_self(),
					SCHED_FIFO, &param) == 0);

	__Tcall_assert(tfd, evl_attach_self("mutex-pp:%d", getpid()));
	__Tcall_assert(ret, evl_clear_thread_mode(tfd, EVL_T_WOLI, NULL));

	__Texpr_assert(pthread_mutexattr_init(&attr) == 0);
	__Texpr_assert(pthread_mutexattr_setprotocol(&attr,
						PTHREAD_PRIO_PROTECT) == 0);
	__Texpr_assert(pthread_mutexattr_setprioceiling(&attr,
							HIGH_PRIO) == 0);
	__Texpr_assert(__EVL(pthread_mutex_init)(&pp_lock, &attr) == 0);
	__Texpr_assert(pthread_mutexattr_destroy(&attr) == 0);

	__Texpr_assert(__EVL(pthread_mutex_getprioceiling)(&pp_lock,
							&ceiling) == 0);
	__Texpr_assert(ceiling == HIGH_PRIO);
	check_ceiling(tfd, &pp_lock, HIGH_PRIO);

	ret = __EVL(pthread_mutex_setprioceiling)(&pp_lock, MEDIUM_PRIO,
						&ceiling);
	__Texpr_assert(ret == 0);
	__Texpr_assert(ceiling == HIGH_PRIO);
	__Texpr_assert(__EVL(pthread_mutex_getprioceiling)(&pp_lock,
							&ceiling) == 0);
	__Texpr_assert(ceiling == MEDIUM_PRIO);
	check_ceiling(tfd, &pp_lock, MEDIUM_PRIO);

	/*
	 * Check that the ceiling may change while we hold the lock,
	 * applying from the next locking on.
	 */
	__Texpr_assert(__EVL(pthread_mutex_lock)(&pp_lock) == 0);
	ret = __EVL(pthread_mutex_setprioceiling)(&pp_lock, HIGH_PRIO,
						&ceiling);
	__Texpr_assert(ret == 0);
	__Texpr_assert(ceiling == MEDIUM_PRIO);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&pp_lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&pp_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_getprioceiling)(&pp_lock,
							&ceiling) == 0);
	__Texpr_assert(ceiling == HIGH_PRIO);
	check_ceiling(tfd, &pp_lock, HIGH_PRIO);

	/* Out-of-range ceilings should be rejected, keeping the current. */
	ret = __EVL(pthread_mutex_setprioceiling)(&pp_lock, 0, NULL);
	__Texpr_assert(ret == EINVAL);
	ceiling = sched_get_priority_max(SCHED_FIFO) + 1;
	ret = __EVL(pthread_mutex_setprioceiling)(&pp_lock, ceiling, NULL);
	__Texpr_assert(ret == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_getprioceiling)(&pp_lock,
							&ceiling) == 0);
	__Texpr_assert(ceiling == HIGH_PRIO);

	__Texpr_assert(__EVL(pthread_mutex_destroy)(&pp_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_getprioceiling)(&pp_lock,
							&ceiling) == EINVAL);

	/* A PI mutex has no ceiling priority. */
	__Texpr_assert(pthread_mutexattr_init(&attr) == 0);
	__Texpr_assert(pthread_mutexattr_setprotocol(&attr,
						PTHREAD_PRIO_INHERIT) == 0);
	__Texpr_assert(__EVL(pthread_mutex_init)(&pi_lock, &attr) == 0);
	__Texpr_assert(pthread_mutexattr_destroy(&attr) == 0);
	__Texpr_assert(__EVL(pthread_mutex_getprioceiling)(&pi_lock,
							&ceiling) == EINVAL);
	ret = __EVL(pthread_mutex_setprioceiling)(&pi_lock, HIGH_PRIO, NULL);
	__Texpr_assert(ret == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&pi_lock) == 0);

	return 0;
}
