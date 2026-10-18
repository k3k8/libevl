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
	sem_t sem;
};

static void *sem_poster(void *arg)
{
	struct test_context *p = arg;
	int ret, tfd;

	__Tcall_assert(tfd, evl_attach_self("sem-wait-poster:%d", getpid()));
	__Tcall_errno_assert(ret, __EVL(sem_post)(&p->sem));

	return NULL;
}

int main(int argc, char *argv[])
{
	struct test_context c;
	pthread_t poster;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("sem-wait:%d", getpid()));

	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.sem, 0, 0));
	new_thread(&poster, SCHED_FIFO, 1, sem_poster, &c);

	__Tcall_errno_assert(ret, __EVL(sem_wait)(&c.sem));
	pthread_join(poster, NULL);

	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.sem));

	return 0;
}
