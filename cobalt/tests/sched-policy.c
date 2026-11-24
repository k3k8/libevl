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
#include <cobalt/sched.h>
#include <cobalt/semaphore.h>
#include "helpers.h"

struct test_context {
	sem_t ready;
	sem_t go;
	pid_t tid;
};

static void *sched_target(void *arg)
{
	struct test_context *p = arg;
	int ret;

	p->tid = gettid();
	__Tcall_errno_assert(ret, __EVL(sem_post)(&p->ready));
	__Tcall_errno_assert(ret, __EVL(sem_wait)(&p->go));

	return NULL;
}

static void check_range(int policy, int min, int max)
{
	__Texpr_assert(__EVL(sched_get_priority_min)(policy) == min);
	__Texpr_assert(__EVL(sched_get_priority_max)(policy) == max);
}

static int set_scheduler(pid_t pid, int policy, int prio)
{
	struct sched_param param;

	param.sched_priority = prio;

	return __EVL(sched_setscheduler)(pid, policy, &param);
}

static void check_scheduler(pid_t pid, int policy, int prio)
{
	struct sched_eparam eparam;
	int ret;

	memset(&eparam, 0xff, sizeof(eparam));
	__Tcall_errno_assert(ret, sched_egetscheduler(pid, &eparam));
	__Texpr_assert(ret == policy);
	__Texpr_assert(eparam.evl.sched_policy == policy);
	__Texpr_assert(eparam.evl.sched_priority == prio);
	__Texpr_assert(eparam.std.sched_priority == prio);
	/* The regular call should map SCHED_WEAK to a standard policy. */
	__Tcall_errno_assert(ret, __EVL(sched_getscheduler)(pid));
	if (policy == SCHED_WEAK)
		__Texpr_assert(ret == (prio ? SCHED_FIFO : SCHED_OTHER));
	else
		__Texpr_assert(ret == policy);
}

int main(int argc, char *argv[])
{
	struct sched_eparam eparam;
	struct sched_param param;
	struct test_context c;
	pthread_t target;
	int tfd, ret;

	/*
	 * SCHED_WEAK priorities should range from 0 up to the
	 * SCHED_FIFO max, and both SCHED_QUOTA and SCHED_TP must use
	 * the SCHED_FIFO range.
	 */
	check_range(SCHED_FIFO, 1, 99);
	check_range(SCHED_RR, 1, 99);
	check_range(SCHED_OTHER, 0, 0);
	check_range(SCHED_WEAK, 0, 99);
	check_range(SCHED_QUOTA, 1, 99);
	check_range(SCHED_TP, 1, 99);
	__Fcall_assert(ret, __EVL(sched_get_priority_min)(1234));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, __EVL(sched_get_priority_max)(1234));
	__Texpr_assert(errno == EINVAL);

	__Tcall_assert(tfd, evl_attach_self("sched-policy:%d", getpid()));

	__Tcall_errno_assert(ret, set_scheduler(0, SCHED_FIFO, 10));
	check_scheduler(0, SCHED_FIFO, 10);
	check_scheduler(gettid(), SCHED_FIFO, 10);

	/* The former policy should come back on success. */
	__Tcall_errno_assert(ret, set_scheduler(gettid(), SCHED_WEAK, 5));
	__Texpr_assert(ret == SCHED_FIFO);
	check_scheduler(0, SCHED_WEAK, 5);
	__Texpr_assert(__EVL(pthread_getschedparam)(pthread_self(),
						&ret, &param) == 0);
	__Texpr_assert(ret == SCHED_FIFO && param.sched_priority == 5);

	/* SCHED_OTHER and SCHED_BATCH are translated to SCHED_WEAK. */
	__Tcall_errno_assert(ret, set_scheduler(0, SCHED_OTHER, 0));
	check_scheduler(0, SCHED_WEAK, 0);
	__Texpr_assert(__EVL(pthread_getschedparam)(pthread_self(),
						&ret, &param) == 0);
	__Texpr_assert(ret == SCHED_OTHER && param.sched_priority == 0);

	__Tcall_errno_assert(ret, set_scheduler(0, SCHED_FIFO, 10));
	__Tcall_errno_assert(ret, set_scheduler(0, SCHED_BATCH, 0));
	check_scheduler(0, SCHED_WEAK, 0);

	/* Check that we can pass a round-robin quantum to the extended call. */
	memset(&eparam, 0, sizeof(eparam));
	eparam.evl.sched_priority = 11;
	eparam.evl.sched_rr_quantum.tv_nsec = 10000000;
	__Tcall_errno_assert(ret, sched_esetscheduler(0, SCHED_RR, &eparam));
	/* We expect the former EVL policy as is, i.e. SCHED_WEAK here. */
	__Texpr_assert(ret == SCHED_WEAK);
	check_scheduler(0, SCHED_RR, 11);

	/*
	 * Same testing logic than pthread_setschedparam() has:
	 * rejection without any change is expected from the core.
	 */
	__Fcall_assert(ret, set_scheduler(0, SCHED_FIFO, 0));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, set_scheduler(0, SCHED_FIFO, 100));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, set_scheduler(0, SCHED_OTHER, 2));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, set_scheduler(0, SCHED_WEAK, 100));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, set_scheduler(0, SCHED_QUOTA, 1));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, set_scheduler(0, SCHED_TP, 1));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, set_scheduler(0, 1234, 1));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, sched_esetscheduler(0, 1234, &eparam));
	__Texpr_assert(errno == EINVAL);
	check_scheduler(0, SCHED_RR, 11);

	__Tcall_errno_assert(ret, set_scheduler(0, SCHED_FIFO, 10));
	/* SCHED_RR should get a default quantum when none is given. */
	__Tcall_errno_assert(ret, set_scheduler(0, SCHED_RR, 12));
	check_scheduler(0, SCHED_RR, 12);
	memset(&eparam, 0, sizeof(eparam));
	__Tcall_errno_assert(ret, sched_egetscheduler(0, &eparam));
	__Texpr_assert(eparam.evl.sched_rr_quantum.tv_sec > 0 ||
		eparam.evl.sched_rr_quantum.tv_nsec > 0);

	__Tcall_errno_assert(ret, set_scheduler(0, SCHED_FIFO, 2));

	/* Check that invalid pids are caught. */
	__Fcall_assert(ret, __EVL(sched_getscheduler)(-1));
	__Texpr_assert(errno == EINVAL);
	__Fcall_assert(ret, __EVL(sched_getscheduler)(INT_MAX));
	__Texpr_assert(errno == ESRCH);
	__Fcall_assert(ret, set_scheduler(INT_MAX, SCHED_FIFO, 1));
	__Texpr_assert(errno == ESRCH);

	memset(&c, 0, sizeof(c));
	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.ready, 0, 0));
	__Tcall_errno_assert(ret, __EVL(sem_init)(&c.go, 0, 0));
	__Texpr_assert(__EVL(pthread_create)(&target, NULL,
					sched_target, &c) == 0);
	__Tcall_errno_assert(ret, __EVL(sem_wait)(&c.ready));
	check_scheduler(c.tid, SCHED_FIFO, 2);

	__Tcall_errno_assert(ret, set_scheduler(c.tid, SCHED_FIFO, 8));
	check_scheduler(c.tid, SCHED_FIFO, 8);
	__Tcall_errno_assert(ret, set_scheduler(c.tid, SCHED_WEAK, 3));
	check_scheduler(c.tid, SCHED_WEAK, 3);
	__Fcall_assert(ret, set_scheduler(c.tid, SCHED_FIFO, 0));
	__Texpr_assert(errno == EINVAL);
	check_scheduler(c.tid, SCHED_WEAK, 3);
	check_scheduler(0, SCHED_FIFO, 2);

	__Tcall_errno_assert(ret, __EVL(sem_post)(&c.go));
	__Texpr_assert(__EVL(pthread_join)(target, NULL) == 0);

	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.go));
	__Tcall_errno_assert(ret, __EVL(sem_destroy)(&c.ready));

	return 0;
}
