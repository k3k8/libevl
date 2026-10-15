/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <stdbool.h>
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
	struct evl_sem done;
};

static void *get_sched(void *arg)
{
	struct test_context *p = arg;

	__Texpr_assert(pthread_egetschedparam(pthread_self(), &p->policy,
					&p->eparam) == 0);

	return p;
}

static void *notify_done(void *arg)
{
	struct test_context *p = arg;
	int ret;

	get_sched(p);
	__Tcall_assert(ret, evl_put_sem(&p->done));

	return NULL;
}

static void spawn_and_join(const pthread_attr_t *attr,
			struct test_context *p)
{
	void *retval = NULL;
	pthread_t tid;

	memset(p, 0, sizeof(*p));
	__Texpr_assert(__EVL(pthread_create)(&tid, attr, get_sched, p) == 0);
	__Texpr_assert(__EVL(pthread_join)(tid, &retval) == 0);
	__Texpr_assert(retval == p);
}

static void espawn_and_join(const pthread_eattr_t *eattr,
			struct test_context *p)
{
	void *retval = NULL;
	pthread_t tid;

	memset(p, 0, sizeof(*p));
	__Texpr_assert(pthread_ecreate(&tid, eattr, get_sched, p) == 0);
	__Texpr_assert(__EVL(pthread_join)(tid, &retval) == 0);
	__Texpr_assert(retval == p);
}

int main(int argc, char *argv[])
{
	struct sched_eparam eparam;
	struct sched_param param;
	struct test_context c;
	pthread_eattr_t eattr;
	pthread_attr_t attr;
	int tfd, sfd, ret;
	pthread_t tid;
	char *name;

	__Tcall_assert(tfd, evl_attach_self("pthread-create:%d", getpid()));

	param.sched_priority = 3;
	__Texpr_assert(__EVL(pthread_setschedparam)(pthread_self(),
						SCHED_FIFO, &param) == 0);

	/* By default, a new thread should inherit our scheduling. */
	spawn_and_join(NULL, &c);
	__Texpr_assert(c.policy == SCHED_FIFO);
	__Texpr_assert(c.eparam.evl.sched_priority == 3);

	__Texpr_assert(__EVL(pthread_attr_init)(&attr) == 0);
	spawn_and_join(&attr, &c);
	__Texpr_assert(c.policy == SCHED_FIFO);
	__Texpr_assert(c.eparam.evl.sched_priority == 3);

	/*
	 * Explicit parameters are expected to apply to both oob and
	 * in-band sides.
	 */
	param.sched_priority = 7;
	__Texpr_assert(pthread_attr_setinheritsched(&attr,
						PTHREAD_EXPLICIT_SCHED) == 0);
	__Texpr_assert(pthread_attr_setschedpolicy(&attr, SCHED_FIFO) == 0);
	__Texpr_assert(pthread_attr_setschedparam(&attr, &param) == 0);
	spawn_and_join(&attr, &c);
	__Texpr_assert(c.policy == SCHED_FIFO);
	__Texpr_assert(c.eparam.evl.sched_priority == 7);
	__Texpr_assert(c.eparam.std.sched_priority == 7);
	pthread_attr_destroy(&attr);

	espawn_and_join(NULL, &c);
	__Texpr_assert(c.policy == SCHED_FIFO);
	__Texpr_assert(c.eparam.evl.sched_priority == 3);

	/*
	 * Unless PTHREAD_EXPLICIT_SCHED is set, the scheduling
	 * parameters in the EVL-specific attributes should be ignored,
	 * the new thread inheriting ours instead.
	 */
	__Texpr_assert(pthread_eattr_init(&eattr) == 0);
	memset(&eparam, 0, sizeof(eparam));
	eparam.evl.sched_priority = 40;
	__Texpr_assert(pthread_eattr_setschedparam(&eattr, &eparam) == 0);
	__Texpr_assert(pthread_eattr_setschedpolicy(&eattr, SCHED_FIFO) == 0);
	espawn_and_join(&eattr, &c);
	__Texpr_assert(c.policy == SCHED_FIFO);
	__Texpr_assert(c.eparam.evl.sched_priority == 3);

	__Texpr_assert(pthread_eattr_setinheritsched(&eattr,
						PTHREAD_EXPLICIT_SCHED) == 0);
	espawn_and_join(&eattr, &c);
	__Texpr_assert(c.policy == SCHED_FIFO);
	__Texpr_assert(c.eparam.evl.sched_priority == 40);

	/* SCHED_WEAK should carry the priority to the in-band side as well. */
	eparam.evl.sched_priority = 5;
	__Texpr_assert(pthread_eattr_setschedparam(&eattr, &eparam) == 0);
	__Texpr_assert(pthread_eattr_setschedpolicy(&eattr, SCHED_WEAK) == 0);
	espawn_and_join(&eattr, &c);
	__Texpr_assert(c.policy == SCHED_WEAK);
	__Texpr_assert(c.eparam.evl.sched_priority == 5);
	__Texpr_assert(c.eparam.std.sched_priority == 5);

	__Texpr_assert(pthread_eattr_setdetachstate(&eattr,
						PTHREAD_CREATE_DETACHED) == 0);
	memset(&c, 0, sizeof(c));
	name = get_unique_name(EVL_MONITOR_DEV, 0);
	__Tcall_assert(sfd, evl_new_sem(&c.done, "%s", name));
	__Texpr_assert(pthread_ecreate(&tid, &eattr, notify_done, &c) == 0);
	__Tcall_assert(ret, evl_get_sem(&c.done));
	__Texpr_assert(c.policy == SCHED_WEAK);
	__Texpr_assert(c.eparam.evl.sched_priority == 5);
	__Tcall_assert(ret, evl_close_sem(&c.done));

	__Texpr_assert(pthread_eattr_setdetachstate(&eattr,
						PTHREAD_CREATE_JOINABLE) == 0);
	/*
	 * Check that the priority is consistent with the scheduling
	 * class, and that unknown policies are rejected.
	 */
	eparam.evl.sched_priority = 0;
	__Texpr_assert(pthread_eattr_setschedparam(&eattr, &eparam) == 0);
	__Texpr_assert(pthread_eattr_setschedpolicy(&eattr, SCHED_FIFO) == 0);
	__Texpr_assert(pthread_ecreate(&tid, &eattr, get_sched, &c) == EINVAL);

	eparam.evl.sched_priority = 3;
	__Texpr_assert(pthread_eattr_setschedparam(&eattr, &eparam) == 0);
	__Texpr_assert(pthread_eattr_setschedpolicy(&eattr, SCHED_OTHER) == 0);
	__Texpr_assert(pthread_ecreate(&tid, &eattr, get_sched, &c) == EINVAL);

	__Texpr_assert(pthread_eattr_setschedpolicy(&eattr, 1234) == 0);
	__Texpr_assert(pthread_ecreate(&tid, &eattr, get_sched, &c) == EINVAL);

	__Texpr_assert(pthread_eattr_destroy(&eattr) == 0);

	return 0;
}
