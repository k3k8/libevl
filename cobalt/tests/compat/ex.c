/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <limits.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/pthread.h>
#include <cobalt/compat/pthread.h>
#include <cobalt/compat/sched.h>
#include <cobalt/compat/sys/cobalt.h>
#include "helpers.h"

static void *ex_thread(void *arg)
{
	struct cobalt_threadstat stat;
	struct sched_param_ex param_ex;
	int policy;

	__Texpr_assert(pthread_getschedparam_ex(pthread_self(),
					&policy, &param_ex) == 0);
	__Texpr_assert(policy == SCHED_FIFO);
	__Texpr_assert(param_ex.sched_priority == 10);
	__Texpr_assert(cobalt_thread_stat(0, &stat) == 0);
	__Texpr_assert(stat.cprio == 10);

	cobalt_thread_harden();
	__Texpr_assert(!(cobalt_thread_mode() & XNRELAX));
	cobalt_thread_relax();
	__Texpr_assert(cobalt_thread_mode() & XNRELAX);

	return NULL;
}

int main(int argc, char *argv[])
{
	struct sched_param_ex param_ex;
	unsigned long long t0, t1;
	pthread_attr_ex_t attr_ex;
	struct cobalt_threadstat stat;
	pthread_t tid;
	int tfd, ret, policy;

	__Tcall_assert(tfd, evl_attach_self("compat-ex:%d", getpid()));

	/* The defaults should match those of v3. */
	__Texpr_assert(pthread_attr_init_ex(&attr_ex) == 0);
	__Texpr_assert(pthread_attr_getschedpolicy_ex(&attr_ex, &policy) == 0);
	__Texpr_assert(policy == SCHED_OTHER);

	param_ex.sched_priority = 10;
	__Texpr_assert(pthread_attr_setinheritsched_ex(&attr_ex,
						PTHREAD_EXPLICIT_SCHED) == 0);
	__Texpr_assert(pthread_attr_setschedpolicy_ex(&attr_ex,
						SCHED_FIFO) == 0);
	__Texpr_assert(pthread_attr_setschedparam_ex(&attr_ex,
						&param_ex) == 0);
	__Texpr_assert(pthread_create_ex(&tid, &attr_ex, ex_thread, NULL) == 0);
	__Texpr_assert(pthread_join(tid, NULL) == 0);
	__Texpr_assert(pthread_attr_destroy_ex(&attr_ex) == 0);

	/* A round-robin quantum should survive the conversion both ways. */
	param_ex.sched_priority = 12;
	param_ex.sched_rr_quantum.tv_sec = 0;
	param_ex.sched_rr_quantum.tv_nsec = 10000000;
	ret = pthread_setschedparam_ex(pthread_self(), SCHED_RR, &param_ex);
	__Texpr_assert(ret == 0);
	__Texpr_assert(pthread_getschedparam_ex(pthread_self(),
					&policy, &param_ex) == 0);
	__Texpr_assert(policy == SCHED_RR && param_ex.sched_priority == 12);
	__Texpr_assert(param_ex.sched_rr_quantum.tv_sec == 0 &&
		param_ex.sched_rr_quantum.tv_nsec == 10000000);

	param_ex.sched_priority = 3;
	__Tcall_errno_assert(ret, sched_setscheduler_ex(0, SCHED_FIFO,
							&param_ex));
	__Tcall_errno_assert(ret, sched_getscheduler_ex(0, &policy, &param_ex));
	__Texpr_assert(policy == SCHED_FIFO && param_ex.sched_priority == 3);

	__Texpr_assert(sched_get_priority_min_ex(SCHED_WEAK) == 0);
	__Texpr_assert(sched_get_priority_max_ex(SCHED_WEAK) ==
		sched_get_priority_max(SCHED_FIFO));

	/* Unknown threads should not be found. */
	__Texpr_assert(cobalt_thread_stat(INT_MAX, &stat) == -ESRCH);

	t0 = cobalt_read_ns();
	t1 = cobalt_read_ns();
	__Texpr_assert(t1 >= t0);

	return 0;
}
