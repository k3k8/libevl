/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/time.h>
#include <cobalt/mqueue.h>
#include "helpers.h"

int main(int argc, char *argv[])
{
	struct timespec now, timeout;
	struct mq_attr attr;
	unsigned int prio;
	char name[64];
	int tfd, ret;
	ssize_t len;
	mqd_t mqd;

	__Tcall_assert(tfd, evl_attach_self("mq-timed:%d", getpid()));

	snprintf(name, sizeof(name), "/mq-timed:%d", getpid());
	attr.mq_flags = 0;
	attr.mq_maxmsg = 1;
	attr.mq_msgsize = sizeof(int);
	attr.mq_curmsgs = 0;
	__Tcall_errno_assert(mqd, __EVL(mq_open)(name, O_RDWR|O_CREAT|O_EXCL,
						0600, &attr));
	__Tcall_errno_assert(ret, __EVL(mq_unlink)(name));

	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_REALTIME, &now));
	timespec_add_ns(&timeout, &now, 10000000);
	__Fcall_assert(len, __EVL(mq_timedreceive)(mqd, (char *)&ret,
						sizeof(ret), &prio, &timeout));
	__Texpr_assert(errno == ETIMEDOUT);

	timeout.tv_sec = 0;
	timeout.tv_nsec = 0;
	__Fcall_assert(len, __EVL(mq_timedreceive)(mqd, (char *)&ret,
						sizeof(ret), &prio, &timeout));
	__Texpr_assert(errno == ETIMEDOUT);

	/* The timeout is mandatory, NULL does not mean 'infinite' here. */
	__Fcall_assert(len, __EVL(mq_timedreceive)(mqd, (char *)&ret,
						sizeof(ret), &prio, NULL));
	__Texpr_assert(errno == EINVAL);

	/*
	 * With room in the queue, the send should succeed whatever the
	 * timeout, even a date in the past.
	 */
	__Tcall_errno_assert(ret, __EVL(mq_timedsend)(mqd, (char *)&tfd,
						sizeof(tfd), 0, &timeout));

	/* The queue is full now, so we expect the next send to time out. */
	__Tcall_errno_assert(ret, __EVL(clock_gettime)(CLOCK_REALTIME, &now));
	timespec_add_ns(&timeout, &now, 10000000);
	__Fcall_assert(ret, __EVL(mq_timedsend)(mqd, (char *)&tfd,
						sizeof(tfd), 0, &timeout));
	__Texpr_assert(errno == ETIMEDOUT);

	__Fcall_assert(ret, __EVL(mq_timedsend)(mqd, (char *)&tfd,
						sizeof(tfd), 0, NULL));
	__Texpr_assert(errno == EINVAL);

	/*
	 * Our timeout has expired by now, which should not matter since
	 * a message is waiting.
	 */
	__Tcall_errno_assert(len,
			__EVL(mq_timedreceive)(mqd, (char *)&ret,
					sizeof(ret), &prio, &timeout));
	__Texpr_assert(len == sizeof(ret) && ret == tfd && prio == 0);

	__Tcall_errno_assert(ret, __EVL(mq_close)(mqd));

	return 0;
}
