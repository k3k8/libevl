/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <limits.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <evl/thread.h>
#include <cobalt/pthread.h>
#include "helpers.h"

int main(int argc, char *argv[])
{
	int policy, inheritsched, detachstate, scope;
	struct sched_eparam eparam;
	size_t stacksize, defsize;
	pthread_eattr_t eattr;
	pthread_attr_t attr;

	defsize = EVL_STACK_DEFAULT;

	/*
	 * The libcobalt version of pthread_attr_init() should set the
	 * stack size to EVL_STACK_DEFAULT, instead of the *libc default.
	 */
	__Texpr_assert(__EVL(pthread_attr_init)(&attr) == 0);
	__Texpr_assert(pthread_attr_getstacksize(&attr, &stacksize) == 0);
	__Texpr_assert(stacksize == defsize);
	pthread_attr_destroy(&attr);

	/*
	 * We expect the defaults to match those of regular threads,
	 * except for the stack size.
	 */
	__Texpr_assert(pthread_eattr_init(&eattr) == 0);
	__Texpr_assert(pthread_eattr_getschedpolicy(&eattr, &policy) == 0);
	__Texpr_assert(policy == SCHED_OTHER);
	memset(&eparam, 0xff, sizeof(eparam));
	__Texpr_assert(pthread_eattr_getschedparam(&eattr, &eparam) == 0);
	__Texpr_assert(eparam.evl.sched_policy == SCHED_OTHER);
	__Texpr_assert(eparam.evl.sched_priority == 0);
	__Texpr_assert(eparam.std.sched_priority == 0);
	__Texpr_assert(pthread_eattr_getinheritsched(&eattr,
						&inheritsched) == 0);
	__Texpr_assert(inheritsched == PTHREAD_INHERIT_SCHED);
	__Texpr_assert(pthread_eattr_getdetachstate(&eattr, &detachstate) == 0);
	__Texpr_assert(detachstate == PTHREAD_CREATE_JOINABLE);
	__Texpr_assert(pthread_eattr_getstacksize(&eattr, &stacksize) == 0);
	__Texpr_assert(stacksize == defsize);
	__Texpr_assert(pthread_eattr_getscope(&eattr, &scope) == 0);
	__Texpr_assert(scope == PTHREAD_SCOPE_SYSTEM);

	__Texpr_assert(pthread_eattr_setschedpolicy(&eattr, SCHED_FIFO) == 0);
	__Texpr_assert(pthread_eattr_getschedpolicy(&eattr, &policy) == 0);
	__Texpr_assert(policy == SCHED_FIFO);
	__Texpr_assert(pthread_eattr_setschedpolicy(&eattr, SCHED_WEAK) == 0);
	__Texpr_assert(pthread_eattr_getschedpolicy(&eattr, &policy) == 0);
	__Texpr_assert(policy == SCHED_WEAK);
	/*
	 * Here and below, a rejected setting should leave the current
	 * one in place.
	 */
	__Texpr_assert(pthread_eattr_setschedpolicy(&eattr, -1) == EINVAL);
	__Texpr_assert(pthread_eattr_getschedpolicy(&eattr, &policy) == 0);
	__Texpr_assert(policy == SCHED_WEAK);

	/* The policy explicitly given with the parameters prevails. */
	memset(&eparam, 0, sizeof(eparam));
	eparam.evl.sched_policy = SCHED_RR;
	eparam.evl.sched_priority = 42;
	eparam.evl.sched_rr_quantum.tv_nsec = 5000000;
	__Texpr_assert(pthread_eattr_setschedparam(&eattr, &eparam) == 0);
	memset(&eparam, 0, sizeof(eparam));
	__Texpr_assert(pthread_eattr_getschedparam(&eattr, &eparam) == 0);
	__Texpr_assert(eparam.evl.sched_policy == SCHED_RR);
	__Texpr_assert(eparam.evl.sched_priority == 42);
	__Texpr_assert(eparam.evl.sched_rr_quantum.tv_sec == 0);
	__Texpr_assert(eparam.evl.sched_rr_quantum.tv_nsec == 5000000);
	__Texpr_assert(eparam.std.sched_priority == 42);
	__Texpr_assert(pthread_eattr_getschedpolicy(&eattr, &policy) == 0);
	__Texpr_assert(policy == SCHED_RR);

	__Texpr_assert(pthread_eattr_setinheritsched(&eattr,
						PTHREAD_EXPLICIT_SCHED) == 0);
	__Texpr_assert(pthread_eattr_getinheritsched(&eattr,
						&inheritsched) == 0);
	__Texpr_assert(inheritsched == PTHREAD_EXPLICIT_SCHED);
	__Texpr_assert(pthread_eattr_setinheritsched(&eattr, 1234) == EINVAL);
	__Texpr_assert(pthread_eattr_getinheritsched(&eattr,
						&inheritsched) == 0);
	__Texpr_assert(inheritsched == PTHREAD_EXPLICIT_SCHED);

	__Texpr_assert(pthread_eattr_setdetachstate(&eattr,
						PTHREAD_CREATE_DETACHED) == 0);
	__Texpr_assert(pthread_eattr_getdetachstate(&eattr, &detachstate) == 0);
	__Texpr_assert(detachstate == PTHREAD_CREATE_DETACHED);
	__Texpr_assert(pthread_eattr_setdetachstate(&eattr, 1234) == EINVAL);
	__Texpr_assert(pthread_eattr_getdetachstate(&eattr, &detachstate) == 0);
	__Texpr_assert(detachstate == PTHREAD_CREATE_DETACHED);

	__Texpr_assert(pthread_eattr_setstacksize(&eattr, defsize * 2) == 0);
	__Texpr_assert(pthread_eattr_getstacksize(&eattr, &stacksize) == 0);
	__Texpr_assert(stacksize == defsize * 2);
	__Texpr_assert(pthread_eattr_setstacksize(&eattr,
						PTHREAD_STACK_MIN - 1) == EINVAL);
	__Texpr_assert(pthread_eattr_getstacksize(&eattr, &stacksize) == 0);
	__Texpr_assert(stacksize == defsize * 2);

	/* Only the system scope is supported. */
	__Texpr_assert(pthread_eattr_setscope(&eattr, PTHREAD_SCOPE_SYSTEM) == 0);
	__Texpr_assert(pthread_eattr_setscope(&eattr,
					PTHREAD_SCOPE_PROCESS) == ENOTSUP);
	__Texpr_assert(pthread_eattr_getscope(&eattr, &scope) == 0);
	__Texpr_assert(scope == PTHREAD_SCOPE_SYSTEM);

	__Texpr_assert(pthread_eattr_destroy(&eattr) == 0);

	return 0;
}
