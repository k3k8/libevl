/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <unistd.h>
#include <evl/clock.h>
#include <evl/evl.h>
#include <evl/mq.h>
#include "helpers.h"

#define MSGSIZE  8

int main(int argc, char *argv[])
{
	struct timespec now, timeout;
	struct evl_mq mq, nbmq;
	char buf[MSGSIZE];
	int ret, qfd;
	ssize_t len;

	/*
	 * This thread is not attached to the core, so it should not
	 * be allowed to wait for a queue.
	 */
	__Tcall_assert(ret, evl_init());
	__Tcall_assert(qfd, evl_create_mq(&mq, EVL_CLOCK_MONOTONIC, 2,
					MSGSIZE, EVL_CLONE_PRIVATE, NULL));
	__Tcall_assert(qfd, evl_create_mq(&nbmq, EVL_CLOCK_MONOTONIC, 2,
					MSGSIZE,
					EVL_CLONE_PRIVATE|EVL_CLONE_NONBLOCK,
					NULL));

	/* A blocking call should be refused, even if it would not block. */
	buf[0] = 'x';
	__Fcall_assert(ret, evl_send_mq(&mq, buf, 1, 0));
	__Texpr_assert(ret == -EPERM);
	__Tcall_assert(ret, evl_trysend_mq(&mq, buf, 1, 0));
	__Fcall_assert(len, evl_receive_mq(&mq, buf, sizeof(buf), NULL));
	__Texpr_assert(len == -EPERM);
	__Tcall_assert(ret, evl_read_clock(EVL_CLOCK_MONOTONIC, &now));
	timespec_add_ns(&timeout, &now, 10000000);
	__Fcall_assert(len, evl_timedreceive_mq(&mq, buf, sizeof(buf),
						NULL, &timeout));
	__Texpr_assert(len == -EPERM);
	__Tcall_assert(len, evl_tryreceive_mq(&mq, buf, sizeof(buf), NULL));
	__Texpr_assert(len == 1 && buf[0] == 'x');

	/* We expect a non-blocking queue descriptor to work though. */
	__Tcall_assert(ret, evl_send_mq(&nbmq, buf, 1, 0));
	__Tcall_assert(len, evl_receive_mq(&nbmq, buf, sizeof(buf), NULL));
	__Texpr_assert(len == 1);
	__Fcall_assert(len, evl_receive_mq(&nbmq, buf, sizeof(buf), NULL));
	__Texpr_assert(len == -EAGAIN);

	__Tcall_assert(ret, evl_close_mq(&nbmq));
	__Tcall_assert(ret, evl_close_mq(&mq));

	return 0;
}
