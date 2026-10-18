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

int main(int argc, char *argv[])
{
	int tfd, ret, value;
	sem_t sem;

	__Tcall_assert(tfd, evl_attach_self("sem-trywait:%d", getpid()));

	__Tcall_errno_assert(ret, __EVL(sem_init)(&sem, 0, 1));
	__Tcall_errno_assert(ret, __EVL(sem_getvalue)(&sem, &value));
	__Texpr_assert(value == 1);

	__Tcall_errno_assert(ret, __EVL(sem_trywait)(&sem));
	__Tcall_errno_assert(ret, __EVL(sem_getvalue)(&sem, &value));
	__Texpr_assert(value == 0);

	__Fcall_assert(ret, __EVL(sem_trywait)(&sem));
	__Texpr_assert(errno == EAGAIN);

	__Tcall_errno_assert(ret, __EVL(sem_post)(&sem));
	__Tcall_errno_assert(ret, __EVL(sem_post)(&sem));
	__Tcall_errno_assert(ret, __EVL(sem_getvalue)(&sem, &value));
	__Texpr_assert(value == 2);

	/*
	 * With a count of two at this point, the second sem_trywait()
	 * should fail.
	 */
	__Tcall_errno_assert(ret, __EVL(sem_wait)(&sem));
	__Tcall_errno_assert(ret, __EVL(sem_trywait)(&sem));
	__Fcall_assert(ret, __EVL(sem_trywait)(&sem));
	__Texpr_assert(errno == EAGAIN);

	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&sem));
	__Fcall_assert(ret, __EVL(sem_trywait)(&sem));
	__Texpr_assert(errno == EINVAL);

	return 0;
}
