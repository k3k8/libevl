/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <evl/thread.h>
#include <evl/sem.h>
#include <cobalt/pthread.h>
#include "helpers.h"

struct test_context {
	struct sched_eparam eparam;
	int policy;
	struct evl_sem go;
};

static void *sched_target(void *arg)
{
	struct test_context *p = arg;
	int ret;

	__Tcall_assert(ret, evl_get_sem(&p->go));
	__Texpr_assert(pthread_egetschedparam(pthread_self(), &p->policy,
					&p->eparam) == 0);

	return NULL;
}

/*
 * pthread_getschedparam() should report the core's view, mapping the
 * policies the regular API does not know about to standard ones,
 * pthread_egetschedparam() is expected to report them as is.
 */
static void check_sched(pthread_t tid, int policy, int prio)
{
	struct sched_param param;
	int cur_policy;

	param.sched_priority = -1;
	__Texpr_assert(__EVL(pthread_getschedparam)(tid, &cur_policy,
						&param) == 0);
	__Texpr_assert(cur_policy == policy);
	__Texpr_assert(param.sched_priority == prio);
}

static void check_esched(pthread_t tid, int policy, int prio)
{
	struct sched_eparam eparam;
	int cur_policy;

	memset(&eparam, 0xff, sizeof(eparam));
	__Texpr_assert(pthread_egetschedparam(tid, &cur_policy, &eparam) == 0);
	__Texpr_assert(cur_policy == policy);
	__Texpr_assert(eparam.evl.sched_policy == policy);
	__Texpr_assert(eparam.evl.sched_priority == prio);
	__Texpr_assert(eparam.std.sched_priority == prio);
}

static int set_sched(pthread_t tid, int policy, int prio)
{
	struct sched_param param;

	param.sched_priority = prio;

	return __EVL(pthread_setschedparam)(tid, policy, &param);
}

int main(int argc, char *argv[])
{
	struct sched_eparam eparam;
	struct sched_param param;
	pthread_t self, target;
	struct test_context c;
	pthread_attr_t attr;
	int tfd, sfd, ret;
	char *name;

	__Tcall_assert(tfd, evl_attach_self("pthread-schedparam:%d", getpid()));

	self = pthread_self();

	__Texpr_assert(set_sched(self, SCHED_FIFO, 10) == 0);
	check_sched(self, SCHED_FIFO, 10);
	check_esched(self, SCHED_FIFO, 10);

	/*
	 * Through the regular call, a SCHED_WEAK thread shows as
	 * SCHED_OTHER at priority 0. Otherwise, SCHED_FIFO is
	 * reported.
	 */
	__Texpr_assert(set_sched(self, SCHED_WEAK, 0) == 0);
	check_sched(self, SCHED_OTHER, 0);
	check_esched(self, SCHED_WEAK, 0);

	__Texpr_assert(set_sched(self, SCHED_WEAK, 10) == 0);
	check_sched(self, SCHED_FIFO, 10);
	check_esched(self, SCHED_WEAK, 10);

	/*
	 * Conversely, we expect the core to run SCHED_OTHER threads as
	 * SCHED_WEAK.
	 */
	__Texpr_assert(set_sched(self, SCHED_OTHER, 0) == 0);
	check_sched(self, SCHED_OTHER, 0);
	check_esched(self, SCHED_WEAK, 0);

	/* SCHED_BATCH and SCHED_IDLE should be taken as SCHED_OTHER. */
	__Texpr_assert(set_sched(self, SCHED_FIFO, 10) == 0);
	__Texpr_assert(set_sched(self, SCHED_BATCH, 0) == 0);
	check_sched(self, SCHED_OTHER, 0);
	__Texpr_assert(set_sched(self, SCHED_FIFO, 10) == 0);
	__Texpr_assert(set_sched(self, SCHED_IDLE, 0) == 0);
	check_sched(self, SCHED_OTHER, 0);

	/* The extended call must accept a round-robin quantum. */
	memset(&eparam, 0, sizeof(eparam));
	eparam.evl.sched_priority = 12;
	eparam.evl.sched_rr_quantum.tv_nsec = 10000000;
	__Texpr_assert(pthread_esetschedparam(self, SCHED_RR, &eparam) == 0);
	check_sched(self, SCHED_RR, 12);
	memset(&eparam, 0, sizeof(eparam));
	__Texpr_assert(pthread_egetschedparam(self, &ret, &eparam) == 0);
	__Texpr_assert(ret == SCHED_RR);
	__Texpr_assert(eparam.evl.sched_rr_quantum.tv_sec == 0);
	__Texpr_assert(eparam.evl.sched_rr_quantum.tv_nsec == 10000000);

	/* Without a quantum, SCHED_RR still receives a default one. */
	__Texpr_assert(set_sched(self, SCHED_FIFO, 10) == 0);
	__Texpr_assert(set_sched(self, SCHED_RR, 13) == 0);
	check_sched(self, SCHED_RR, 13);
	memset(&eparam, 0, sizeof(eparam));
	__Texpr_assert(pthread_egetschedparam(self, &ret, &eparam) == 0);
	__Texpr_assert(ret == SCHED_RR);
	__Texpr_assert(eparam.evl.sched_rr_quantum.tv_sec > 0 ||
		eparam.evl.sched_rr_quantum.tv_nsec > 0);

	__Texpr_assert(__EVL(pthread_setschedprio)(self, 15) == 0);
	check_sched(self, SCHED_RR, 15);
	__Texpr_assert(__EVL(pthread_setschedprio)(self, 0) == EINVAL);
	__Texpr_assert(__EVL(pthread_setschedprio)(self, 100) == EINVAL);
	check_sched(self, SCHED_RR, 15);

	/* Check that the priority is consistent with the policy. */
	__Texpr_assert(set_sched(self, SCHED_FIFO, 0) == EINVAL);
	__Texpr_assert(set_sched(self, SCHED_FIFO, 100) == EINVAL);
	__Texpr_assert(set_sched(self, SCHED_RR, 0) == EINVAL);
	__Texpr_assert(set_sched(self, SCHED_OTHER, 1) == EINVAL);
	__Texpr_assert(set_sched(self, SCHED_WEAK, -1) == EINVAL);
	__Texpr_assert(set_sched(self, SCHED_WEAK, 100) == EINVAL);
	__Texpr_assert(set_sched(self, SCHED_QUOTA, 1) == EINVAL);
	__Texpr_assert(set_sched(self, SCHED_TP, 1) == EINVAL);
	__Texpr_assert(set_sched(self, 1234, 1) == EINVAL);
	__Texpr_assert(pthread_esetschedparam(self, 1234, &eparam) == EINVAL);
	check_sched(self, SCHED_RR, 15);

	__Texpr_assert(set_sched(self, SCHED_FIFO, 2) == 0);
	check_sched(self, SCHED_FIFO, 2);

	__Texpr_assert(__EVL(pthread_kill)(self, 0) == 0);

	memset(&c, 0, sizeof(c));
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Tcall_assert(sfd, evl_new_sem(&c.go, "%s", name));
	__Texpr_assert(__EVL(pthread_attr_init)(&attr) == 0);
	__Texpr_assert(pthread_attr_setinheritsched(&attr,
						PTHREAD_EXPLICIT_SCHED) == 0);
	__Texpr_assert(pthread_attr_setschedpolicy(&attr, SCHED_FIFO) == 0);
	param.sched_priority = 1;
	__Texpr_assert(pthread_attr_setschedparam(&attr, &param) == 0);
	__Texpr_assert(__EVL(pthread_create)(&target, &attr,
					sched_target, &c) == 0);
	pthread_attr_destroy(&attr);
	check_sched(target, SCHED_FIFO, 1);

	/*
	 * Make sure that a request to change someone's prio doesn't
	 * spill on our settings.
	 */
	__Texpr_assert(set_sched(target, SCHED_FIFO, 20) == 0);
	check_sched(target, SCHED_FIFO, 20);
	__Texpr_assert(__EVL(pthread_setschedprio)(target, 25) == 0);
	check_sched(target, SCHED_FIFO, 25);
	__Texpr_assert(set_sched(target, SCHED_FIFO, 0) == EINVAL);
	__Texpr_assert(set_sched(target, SCHED_QUOTA, 1) == EINVAL);
	check_sched(target, SCHED_FIFO, 25);

	__Texpr_assert(set_sched(target, SCHED_WEAK, 4) == 0);
	check_sched(target, SCHED_FIFO, 4);
	check_esched(target, SCHED_WEAK, 4);
	check_sched(self, SCHED_FIFO, 2);

	__Texpr_assert(__EVL(pthread_kill)(target, 0) == 0);
	__Texpr_assert(__EVL(pthread_kill)(target, -1) == EINVAL);
	__Texpr_assert(__EVL(pthread_kill)(target, _NSIG) == EINVAL);

	__Tcall_assert(ret, evl_put_sem(&c.go));
	__Texpr_assert(__EVL(pthread_join)(target, NULL) == 0);
	__Texpr_assert(c.policy == SCHED_WEAK);
	__Texpr_assert(c.eparam.evl.sched_priority == 4);
	__Texpr_assert(c.eparam.std.sched_priority == 4);

	__Tcall_assert(ret, evl_close_sem(&c.go));

	return 0;
}
