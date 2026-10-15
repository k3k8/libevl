/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <cobalt/pthread.h>

static void *thread_body(void *arg)
{
	__EVL(pthread_yield)();

	return arg;
}

int main(int argc, char *argv[])
{
	int policy, inheritsched, detachstate, scope;
	struct sched_eparam eparam;
	struct sched_param param;
	pthread_eattr_t eattr;
	pthread_attr_t attr;
	size_t stacksize;
	pthread_t ptid;
	void *retval;

	__EVL(pthread_attr_init)(&attr);
	pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
	pthread_attr_setschedpolicy(&attr, SCHED_FIFO);
	param.sched_priority = 10;
	pthread_attr_setschedparam(&attr, &param);
	__EVL(pthread_create)(&ptid, &attr, thread_body, NULL);
	pthread_attr_destroy(&attr);
	__EVL(pthread_join)(ptid, &retval);

	pthread_eattr_init(&eattr);
	pthread_eattr_setinheritsched(&eattr, PTHREAD_EXPLICIT_SCHED);
	pthread_eattr_getinheritsched(&eattr, &inheritsched);
	pthread_eattr_setschedpolicy(&eattr, SCHED_QUOTA);
	pthread_eattr_getschedpolicy(&eattr, &policy);
	eparam.evl.sched_policy = SCHED_QUOTA;
	eparam.evl.sched_priority = 20;
	eparam.evl.sched_quota_group = 1;
	pthread_eattr_setschedparam(&eattr, &eparam);
	pthread_eattr_getschedparam(&eattr, &eparam);
	pthread_eattr_setdetachstate(&eattr, PTHREAD_CREATE_JOINABLE);
	pthread_eattr_getdetachstate(&eattr, &detachstate);
	pthread_eattr_setstacksize(&eattr, 65536);
	pthread_eattr_getstacksize(&eattr, &stacksize);
	pthread_eattr_setscope(&eattr, PTHREAD_SCOPE_SYSTEM);
	pthread_eattr_getscope(&eattr, &scope);
	pthread_ecreate(&ptid, &eattr, thread_body, NULL);
	pthread_eattr_destroy(&eattr);

	__EVL(pthread_getschedparam)(ptid, &policy, &param);
	__EVL(pthread_setschedparam)(ptid, SCHED_FIFO, &param);
	__EVL(pthread_setschedprio)(ptid, 30);
	pthread_egetschedparam(ptid, &policy, &eparam);
	pthread_esetschedparam(ptid, SCHED_TP, &eparam);
	__EVL(pthread_kill)(ptid, 0);
	__EVL(pthread_join)(ptid, &retval);

	return 0;
}
