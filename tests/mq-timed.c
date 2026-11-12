/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <stdlib.h>
#include <evl/thread.h>
#include <evl/clock.h>
#include <evl/mq.h>
#include "helpers.h"

int main(int argc, char *argv[])
{
	struct timespec now, timeout;
	int tfd, qfd, ret;
	struct evl_mq mq;
	char buf[16];

	__Tcall_assert(tfd, evl_attach_self("mq-timed:%d", getpid()));
	__Tcall_assert(qfd, evl_new_mq(&mq, 1, sizeof(buf), "%s",
				get_unique_name(EVL_DEPOT_DEV, 0)));

	__Tcall_assert(ret, evl_read_clock(EVL_CLOCK_MONOTONIC, &now));
	timespec_add_ns(&timeout, &now, 10000000); /* 10ms */
	__Fcall_assert(ret, evl_timedreceive_mq(&mq, buf, sizeof(buf),
						NULL, &timeout));
	__Texpr_assert(ret == -ETIMEDOUT);

	__Tcall_assert(ret, evl_send_mq(&mq, buf, 1, 0));
	__Tcall_assert(ret, evl_read_clock(EVL_CLOCK_MONOTONIC, &now));
	timespec_add_ns(&timeout, &now, 10000000);
	__Fcall_assert(ret, evl_timedsend_mq(&mq, buf, 1, 0, &timeout));
	__Texpr_assert(ret == -ETIMEDOUT);

	__Tcall_assert(ret, evl_timedreceive_mq(&mq, buf, sizeof(buf),
						NULL, &now));
	__Texpr_assert(ret == 1);

	__Tcall_assert(ret, evl_close_mq(&mq));

	return 0;
}
