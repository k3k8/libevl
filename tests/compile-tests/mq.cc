/*
 * SPDX-License-Identifier: MIT
 *
 * COMPILE-TESTING ONLY.
 */

#include <evl/clock.h>
#include <evl/mq.h>

static DEFINE_EVL_MQ(static_mq, 16, 64);

int main(int argc, char *argv[])
{
	struct timespec timeout;
	struct evl_mq mq;
	unsigned int prio;
	char buf[64];
	int count;

	evl_new_mq(&mq, 16, sizeof(buf), "mq");
	evl_create_mq(&mq, EVL_CLOCK_MONOTONIC, 16, sizeof(buf),
		EVL_CLONE_PUBLIC, "mq");
	evl_open_mq(&mq, "mq");
	evl_send_mq(&mq, buf, sizeof(buf), 0);
	evl_trysend_mq(&mq, buf, sizeof(buf), EVL_MQ_PRIO_MAX - 1);
	evl_read_clock(EVL_CLOCK_MONOTONIC, &timeout);
	evl_timedsend_mq(&mq, buf, sizeof(buf), 1, &timeout);
	evl_receive_mq(&mq, buf, sizeof(buf), &prio);
	evl_tryreceive_mq(&mq, buf, sizeof(buf), NULL);
	evl_timedreceive_mq(&mq, buf, sizeof(buf), &prio, &timeout);
	evl_peek_mq(&mq, &count);
	evl_close_mq(&mq);
	evl_send_mq(&static_mq, buf, sizeof(buf), 0);
	evl_close_mq(&static_mq);

	return 0;
}
