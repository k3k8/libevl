/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <evl/thread.h>
#include <evl/sem.h>
#include <evl/clock.h>
#include <cobalt/pthread.h>
#include <cobalt/sched.h>
#include "helpers.h"

#define NR_YIELDS	64

#define LOW_PRIO	10
#define HIGH_PRIO	20

struct test_context {
	int trace[NR_YIELDS * 2];
	struct evl_sem start;
	int pos;
};

static void *sched_yielder(void *arg)
{
	struct test_context *p = arg;
	int ret, n;

	__Tcall_assert(ret, evl_get_sem(&p->start));

	for (n = 0; n < NR_YIELDS; n++) {
		p->trace[p->pos++] = 0;
		__Tcall_errno_assert(ret, __EVL(sched_yield)());
	}

	return NULL;
}

static void *pthread_yielder(void *arg)
{
	struct test_context *p = arg;
	int ret, n;

	__Tcall_assert(ret, evl_get_sem(&p->start));

	for (n = 0; n < NR_YIELDS; n++) {
		p->trace[p->pos++] = 1;
		__Texpr_assert(__EVL(pthread_yield)() == 0);
	}

	return NULL;
}

int main(int argc, char *argv[])
{
	int tfd, sfd, ret, cpu, val, n;
	struct sched_param param;
	pthread_t yielders[2];
	struct test_context c;
	pthread_attr_t attr;
	cpu_set_t affinity;
	char *name;

	/* Pin all threads to the same CPU. */
	cpu = pick_test_cpu(0, false, NULL);
	CPU_ZERO(&affinity);
	CPU_SET(cpu, &affinity);
	__Tcall_errno_assert(ret, sched_setaffinity(0, sizeof(affinity),
						&affinity));

	/*
	 * Not attached yet, these calls should be forwarded to the
	 * in-band kernel.
	 */
	__Tcall_errno_assert(ret, __EVL(sched_yield)());
	__Texpr_assert(__EVL(pthread_yield)() == 0);

	__Tcall_assert(tfd, evl_attach_self("sched-yield:%d", getpid()));

	param.sched_priority = HIGH_PRIO;
	__Texpr_assert(__EVL(pthread_setschedparam)(pthread_self(),
						SCHED_FIFO, &param) == 0);

	memset(&c, 0, sizeof(c));
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Tcall_assert(sfd, evl_new_sem(&c.start, "%s", name));

	param.sched_priority = LOW_PRIO;
	__Texpr_assert(__EVL(pthread_attr_init)(&attr) == 0);
	__Texpr_assert(pthread_attr_setinheritsched(&attr,
						PTHREAD_EXPLICIT_SCHED) == 0);
	__Texpr_assert(pthread_attr_setschedpolicy(&attr, SCHED_FIFO) == 0);
	__Texpr_assert(pthread_attr_setschedparam(&attr, &param) == 0);
	__Texpr_assert(__EVL(pthread_create)(&yielders[0], &attr,
					sched_yielder, &c) == 0);
	__Texpr_assert(__EVL(pthread_create)(&yielders[1], &attr,
					pthread_yielder, &c) == 0);
	pthread_attr_destroy(&attr);

	/* Once attached, we expect the core to handle them out-of-band. */
	__Tcall_errno_assert(ret, __EVL(sched_yield)());
	__Texpr_assert(__EVL(pthread_yield)() == 0);

	__Tcall_assert(ret, evl_switch_oob());
	__Tcall_errno_assert(ret, __EVL(sched_yield)());
	__Texpr_assert(__EVL(pthread_yield)() == 0);
	for (;;) {
		__Tcall_assert(ret, evl_peek_sem(&c.start, &val));
		if (val == -2)
			break;
		__Tcall_assert(ret, evl_usleep(1000));
	}

	__Tcall_assert(ret, evl_put_sem(&c.start));
	__Tcall_assert(ret, evl_put_sem(&c.start));

	for (n = 0; n < 2; n++)
		__Texpr_assert(__EVL(pthread_join)(yielders[n], NULL) == 0);

	/* Check for proper alternation in the traces. */
	__Texpr_assert(c.pos == NR_YIELDS * 2);
	for (n = 1; n < NR_YIELDS * 2; n++)
		__Texpr_assert(c.trace[n] != c.trace[n - 1]);

	__Tcall_assert(ret, evl_close_sem(&c.start));

	return 0;
}
