/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <evl/thread.h>
#include <evl/mq.h>
#include <evl/poll.h>
#include "helpers.h"

#define LOW_PRIO   1
#define HIGH_PRIO  2

#define MAXMSG     4
#define MSG_COUNT  1024
#define MSG_PRIO   7

static struct evl_mq mq;

static int qfd;

static void *receiver(void *arg)
{
	struct evl_poll_event pollset;
	int ret, tfd, pfd, n, val;
	unsigned int prio;
	ssize_t len;

	__Tcall_assert(tfd, evl_attach_self("mq-poll-receiver:%d", getpid()));
	__Tcall_assert(pfd, evl_new_poll());
	__Tcall_assert(ret, evl_add_pollfd(pfd, qfd, POLLIN, evl_nil));

	for (n = 0; n < MSG_COUNT; n++) {
		__Tcall_assert(ret, evl_poll(pfd, &pollset, 1));
		__Texpr_assert(ret == 1);
		__Texpr_assert(pollset.events & POLLIN);
		__Texpr_assert((int)pollset.fd == qfd);
		__Tcall_assert(len, evl_tryreceive_mq(&mq, &val,
						sizeof(val), &prio));
		__Texpr_assert(len == sizeof(val));
		__Texpr_assert(val == n && prio == MSG_PRIO);
	}

	close(pfd);

	return NULL;
}

int main(int argc, char *argv[])
{
	struct evl_poll_event pollset;
	struct sched_param param;
	int tfd, pfd, ret, n;
	void *status = NULL;
	pthread_t tid;

	param.sched_priority = HIGH_PRIO;
	__Texpr_assert(pthread_setschedparam(pthread_self(),
				SCHED_FIFO, &param) == 0);
	__Tcall_assert(tfd, evl_attach_self("mq-poll:%d", getpid()));
	__Tcall_assert(qfd, evl_new_mq(&mq, MAXMSG, sizeof(int), "%s",
				get_unique_name(EVL_DEPOT_DEV, 0)));
	__Tcall_assert(pfd, evl_new_poll());
	__Tcall_assert(ret, evl_add_pollfd(pfd, qfd, POLLOUT, evl_nil));

	new_thread(&tid, SCHED_FIFO, LOW_PRIO, receiver, NULL);

	for (n = 0; n < MSG_COUNT; n++) {
		__Tcall_assert(ret, evl_poll(pfd, &pollset, 1));
		__Texpr_assert(ret == 1);
		__Texpr_assert(pollset.events & POLLOUT);
		__Tcall_assert(ret, evl_trysend_mq(&mq, &n, sizeof(n), MSG_PRIO));
	}

	__Texpr_assert(pthread_join(tid, &status) == 0);
	__Texpr_assert(status == NULL);

	close(pfd);
	__Tcall_assert(ret, evl_close_mq(&mq));

	return 0;
}
