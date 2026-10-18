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
#include <cobalt/semaphore.h>
#include "helpers.h"

struct test_context {
	sem_t start;
	sem_t sem;
};

static void *sem_contend(void *arg)
{
	struct test_context *p = arg;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("sem-destroy-busy-contend:%d",
					getpid()));
	__Tcall_errno_assert(ret, __EVL(sem_post)(&p->start));
	__Tcall_errno_assert(ret, __EVL(sem_wait)(&p->sem));

	return NULL;
}

int main(int argc, char *argv[])
{
	struct test_context c;
	pthread_t contender;
	int tfd, ret, value;

	__Tcall_assert(tfd, evl_attach_self("sem-destroy-busy:%d", getpid()));

	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.sem, 0, 0));
	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.start, 0, 0));
	new_thread(&contender, SCHED_FIFO, 1, sem_contend, &c);

	__Tcall_errno_assert(ret, __EVL(sem_wait)(&c.start));
	/* A depleted sem should report zero (not the negative 'waiter count' value). */
	__Tcall_errno_assert(ret, __EVL(sem_getvalue)(&c.sem, &value));
	__Texpr_assert(value == 0);
	/* Can't delete a pended semaphore. */
	__Fcall_assert(ret, __EVL(sem_destroy)(&c.sem));
	__Texpr_assert(errno == EBUSY);

	__Tcall_errno_assert(ret, __EVL(sem_post)(&c.sem));
	pthread_join(contender, NULL);

	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.sem));
	/* Double-delete must fail. */
	__Fcall_assert(ret, __EVL(sem_destroy)(&c.sem));
	__Texpr_assert(errno == EINVAL);
	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.start));

	return 0;
}
