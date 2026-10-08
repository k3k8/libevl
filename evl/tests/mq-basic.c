/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <evl/thread.h>
#include <evl/mq.h>
#include "helpers.h"

#define MAXMSG   8
#define MSGSIZE  32

static DEFINE_EVL_MQ(static_mq, 2, MSGSIZE);

int main(int argc, char *argv[])
{
	int tfd, qfd, pfd, ret, n;
	char buf[MSGSIZE], *name;
	struct evl_mq mq, peer;
	unsigned int prio;
	ssize_t len;

	__Tcall_assert(tfd, evl_attach_self("mq-basic:%d", getpid()));

	name = get_unique_name(EVL_DEPOT_DEV, 0);
	__Tcall_assert(qfd, evl_create_mq(&mq, EVL_CLOCK_MONOTONIC, MAXMSG,
					MSGSIZE, EVL_CLONE_PUBLIC, "%s", name));
	__Tcall_assert(pfd, evl_open_mq(&peer, "%s", name));

	__Fcall_assert(ret, evl_tryreceive_mq(&mq, buf, sizeof(buf), &prio));
	__Texpr_assert(ret == -EAGAIN);
	__Fcall_assert(ret, evl_send_mq(&mq, buf, MSGSIZE + 1, 0));
	__Texpr_assert(ret == -EMSGSIZE);
	__Fcall_assert(ret, evl_send_mq(&mq, buf, 1, EVL_MQ_PRIO_MAX));
	__Texpr_assert(ret == -EINVAL);
	__Fcall_assert(ret, evl_receive_mq(&mq, buf, MSGSIZE - 1, &prio));
	__Texpr_assert(ret == -EMSGSIZE);

	for (n = 0; n < MAXMSG; n++) {
		memset(buf, n, sizeof(buf));
		__Tcall_assert(ret, evl_send_mq(&mq, buf, n + 1,
						(n * 5) % MAXMSG));
	}

	__Fcall_assert(ret, evl_trysend_mq(&mq, buf, 1, 0));
	__Texpr_assert(ret == -EAGAIN);
	__Tcall_assert(ret, evl_peek_mq(&peer, &n));
	__Texpr_assert(n == MAXMSG);

	for (n = MAXMSG - 1; n >= 0; n--) {
		__Tcall_assert(len, evl_receive_mq(&peer, buf,
						sizeof(buf), &prio));
		__Texpr_assert(prio == (unsigned int)n);
		__Texpr_assert(len == buf[0] + 1);
		__Texpr_assert((buf[0] * 5) % MAXMSG == n);
	}

	__Tcall_assert(ret, evl_peek_mq(&mq, &n));
	__Texpr_assert(n == 0);

	for (n = 0; n < MAXMSG; n++) {
		buf[0] = n;
		__Tcall_assert(ret, evl_trysend_mq(&peer, buf, 1, 3));
	}

	for (n = 0; n < MAXMSG; n++) {
		__Tcall_assert(len, evl_tryreceive_mq(&mq, buf,
						sizeof(buf), NULL));
		__Texpr_assert(len == 1 && buf[0] == n);
	}

	__Tcall_assert(ret, evl_close_mq(&peer));
	__Tcall_assert(ret, evl_close_mq(&mq));
	__Fcall_assert(ret, evl_close_mq(&mq));
	__Texpr_assert(ret == -EINVAL);

	__Tcall_assert(ret, evl_peek_mq(&static_mq, &n));
	__Texpr_assert(n == 0);
	__Tcall_assert(ret, evl_trysend_mq(&static_mq, buf, 2, 1));
	__Tcall_assert(len, evl_tryreceive_mq(&static_mq, buf,
					sizeof(buf), &prio));
	__Texpr_assert(len == 2 && prio == 1);
	__Tcall_assert(ret, evl_close_mq(&static_mq));

	/*
	 * Check that a persistent queue keeps its contents once the
	 * last descriptor is closed, until it is unlinked.
	 */
	name = get_unique_name(EVL_DEPOT_DEV, 1);
	__Tcall_assert(qfd, evl_create_mq(&mq, EVL_CLOCK_MONOTONIC, MAXMSG,
				MSGSIZE, EVL_CLONE_PUBLIC|EVL_CLONE_PERSISTENT,
				"%s", name));
	buf[0] = 'p';
	__Tcall_assert(ret, evl_send_mq(&mq, buf, 1, 2));
	__Tcall_assert(ret, evl_close_mq(&mq));
	__Tcall_assert(pfd, evl_open_mq(&peer, "%s", name));
	__Tcall_assert(len, evl_receive_mq(&peer, buf, sizeof(buf), &prio));
	__Texpr_assert(len == 1 && buf[0] == 'p' && prio == 2);
	__Tcall_assert(ret, evl_unlink_mq("%s", name));
	__Fcall_assert(ret, evl_unlink_mq("%s", name));
	__Texpr_assert(ret == -ENOENT);
	__Fcall_assert(ret, evl_open_mq(&mq, "%s", name));
	__Texpr_assert(ret == -ENOENT);
	__Tcall_assert(ret, evl_close_mq(&peer));

	return 0;
}
