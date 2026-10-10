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
#include <cobalt/mutex.h>
#include "helpers.h"

struct test_context {
	pthread_mutex_t lock;
	struct evl_sem start;
};

static pthread_mutex_t static_lock = PTHREAD_MUTEX_INITIALIZER;

static pthread_mutex_t unused_lock = PTHREAD_MUTEX_INITIALIZER;

static struct test_context c;

static void *mutex_contend(void *arg)
{
	struct test_context *p = arg;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("mutex-basic-contend:%d",
					getpid()));
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&p->lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&p->lock) == EPERM);
	__Tcall_assert(ret, evl_put_sem(&p->start));
	__Texpr_assert(__EVL(pthread_mutex_lock)(&p->lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&p->lock) == 0);

	return NULL;
}

static void *mutex_inband(void *arg)
{
	struct test_context *p = arg;

	/* We have to attach to the core to use mutexes. */
	__Texpr_assert(__EVL(pthread_mutex_lock)(&p->lock) == EPERM);
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&p->lock) == EPERM);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&p->lock) == EPERM);

	return NULL;
}

static void check_relock(int type)
{
	pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	pthread_mutexattr_t attr;

	/*
	 * EVL makes PTHREAD_MUTEX_ERRORCHECK implicit, so expect
	 * EDEADLK instead of deadlocking on relock.
	 */
	__Texpr_assert(pthread_mutexattr_init(&attr) == 0);
	__Texpr_assert(pthread_mutexattr_settype(&attr, type) == 0);
	__Texpr_assert(__EVL(pthread_mutex_init)(&lock, &attr) == 0);
	__Texpr_assert(pthread_mutexattr_destroy(&attr) == 0);

	__Texpr_assert(__EVL(pthread_mutex_lock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&lock) == EDEADLK);
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&lock) == EPERM);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&lock) == 0);
}

int main(int argc, char *argv[])
{
	pthread_t contender, inband;
	int tfd, sfd, ret;
	char *name;

	__Tcall_assert(tfd, evl_attach_self("mutex-basic:%d", getpid()));
	/* We start a thread with the lock held, which is fine here. */
	__Tcall_assert(ret, evl_clear_thread_mode(tfd, EVL_T_WOLI, NULL));

	__Texpr_assert(__EVL(pthread_mutex_unlock)(&static_lock) == EPERM);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&static_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&static_lock) == EDEADLK);
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&static_lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&static_lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&static_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&static_lock) == EPERM);
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&static_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&static_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&static_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&static_lock) == EINVAL);

	/* Destroying a static mutex never used should be fine too. */
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&unused_lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&unused_lock) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&unused_lock) == EINVAL);

	check_relock(PTHREAD_MUTEX_NORMAL);
	check_relock(PTHREAD_MUTEX_ERRORCHECK);
	check_relock(PTHREAD_MUTEX_DEFAULT);

	__Texpr_assert(__EVL(pthread_mutex_init)(&c.lock, NULL) == 0);
	/* Initializing a mutex twice is expected to fail. */
	__Texpr_assert(__EVL(pthread_mutex_init)(&c.lock, NULL) == EBUSY);
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Tcall_assert(sfd, evl_new_sem(&c.start, "%s", name));

	__Texpr_assert(pthread_create(&inband, NULL, mutex_inband, &c) == 0);
	__Texpr_assert(pthread_join(inband, NULL) == 0);

	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == 0);
	new_thread(&contender, SCHED_FIFO, 1, mutex_contend, &c);
	__Tcall_assert(ret, evl_get_sem(&c.start));
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == EBUSY);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);
	__Texpr_assert(pthread_join(contender, NULL) == 0);

	__Texpr_assert(__EVL(pthread_mutex_trylock)(&c.lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == 0);
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == 0);
	/* Nothing should work on a destroyed mutex. */
	__Texpr_assert(__EVL(pthread_mutex_destroy)(&c.lock) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_lock)(&c.lock) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_trylock)(&c.lock) == EINVAL);
	__Texpr_assert(__EVL(pthread_mutex_unlock)(&c.lock) == EINVAL);

	__Tcall_assert(ret, evl_close_sem(&c.start));

	return 0;
}
