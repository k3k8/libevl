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
#include <cobalt/mutex.h>
#include "helpers.h"

static pthread_mutex_t lock;

static void *mutex_contend(void *arg)
{
	struct timespec timeout = { .tv_sec = 0, .tv_nsec = 0 };
	int tfd;

	__Tcall_assert(tfd, evl_attach_self("mutex-recursive-contend:%d",
					getpid()));
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == EPERM);
	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&lock,
						&timeout) == ETIMEDOUT);

	return NULL;
}

int main(int argc, char *argv[])
{
	struct timespec timeout = { .tv_sec = 0, .tv_nsec = 0 };
	pthread_mutexattr_t attr;
	pthread_t contender;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("mutex-recursive:%d", getpid()));
	/* The contender is started while we hold the lock. */
	__Tcall_assert(ret, evl_clear_thread_mode(tfd, EVL_T_WOLI, NULL));

	__Texpr_assert(pthread_mutexattr_init(&attr) == 0);
	__Texpr_assert(pthread_mutexattr_settype(&attr,
						PTHREAD_MUTEX_RECURSIVE) == 0);
	__Texpr_assert(__EVL(pthread_mutex_init)(&lock, &attr) == 0);
	__Texpr_assert(pthread_mutexattr_destroy(&attr) == 0);

	__Texpr_assert(__EVL(pthread_mutex_lock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == EPERM);

	/*
	 * Every locking call should nest, including a timed one with
	 * an expired timeout.
	 */
	__Texpr_assert(__EVL(pthread_mutex_lock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_timedlock)(&lock, &timeout) == 0);

	new_thread(&contender, SCHED_FIFO, 1, mutex_contend, NULL);
	__Texpr_assert(pthread_join(contender, NULL) == 0);

	/* We expect the mutex to remain busy until the last unlock. */
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == EPERM);

	__Texpr_assert(__EVL(pthread_mutex_trylock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&lock) == 0);

	return 0;
}
