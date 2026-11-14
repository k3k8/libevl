/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <evl/thread.h>
#include <evl/clock.h>
#include <cobalt/mqueue.h>
#include "helpers.h"

#define NR_MSGS  64

struct test_context {
	mqd_t mqd;
};

static void *mq_receiver(void *arg)
{
	struct test_context *p = arg;
	unsigned int prio;
	int tfd, n, msg;
	ssize_t len;

	__Tcall_assert(tfd, evl_attach_self("mq-wakeup-receiver:%d", getpid()));

	for (n = 0; n < NR_MSGS; n++) {
		__Tcall_errno_assert(len, __EVL(mq_receive)(p->mqd, (char *)&msg,
							sizeof(msg), &prio));
		__Texpr_assert(len == sizeof(msg) && msg == n && prio == 1);
		/*
		 * Pause now and then, the sender should fill up the
		 * queue then block until the congestion disappears.
		 */
		if (n % 8 == 0)
			evl_usleep(1000);
	}

	return NULL;
}

int main(int argc, char *argv[])
{
	struct test_context c;
	struct mq_attr attr;
	pthread_t receiver;
	int tfd, ret, n;
	char name[64];

	__Tcall_assert(tfd, evl_attach_self("mq-wakeup:%d", getpid()));

	snprintf(name, sizeof(name), "/mq-wakeup:%d", getpid());
	attr.mq_flags = 0;
	attr.mq_maxmsg = 2;
	attr.mq_msgsize = sizeof(int);
	attr.mq_curmsgs = 0;
	__Tcall_errno_assert(c.mqd, __EVL(mq_open)(name, O_RDWR|O_CREAT|O_EXCL,
						0600, &attr));
	__Tcall_errno_assert(ret, __EVL(mq_unlink)(name));

	/* Let the receiver block on the empty queue first. */
	new_thread(&receiver, SCHED_FIFO, 1, mq_receiver, &c);
	evl_usleep(10000);

	for (n = 0; n < NR_MSGS; n++)
		__Tcall_errno_assert(ret, __EVL(mq_send)(c.mqd, (char *)&n,
							sizeof(n), 1));

	pthread_join(receiver, NULL);

	__Tcall_errno_assert(ret, __EVL(mq_close)(c.mqd));

	return 0;
}
