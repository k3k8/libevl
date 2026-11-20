/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <errno.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/compat/unistd.h>
#include <cobalt/compat/sys/select.h>
#include <cobalt/sys/timerfd.h>
#include "helpers.h"

static void arm_timer(int efd, long ns)
{
	struct itimerspec its;
	int ret;

	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = ns;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, 0, &its, NULL));
}

int main(int argc, char *argv[])
{
	int tfd, efd, ret;
	fd_set rfds, xfds;
	struct timeval tv;
	int pipefd[2];
	uint64_t ticks;
	ssize_t len;

	__Tcall_assert(tfd, evl_attach_self("compat-select:%d", getpid()));

	__Tcall_errno_assert(efd, __EVL(timerfd_create)(CLOCK_MONOTONIC, 0));

	/* Make sure nothing pends on an unarmed timer. */
	FD_ZERO(&rfds);
	FD_SET(efd, &rfds);
	tv.tv_sec = 0;
	tv.tv_usec = 0;
	__Tcall_errno_assert(ret,
			__EVL(select)(efd + 1, &rfds, NULL, NULL, &tv));
	__Texpr_assert(ret == 0 && !FD_ISSET(efd, &rfds));
	FD_SET(efd, &rfds);
	tv.tv_usec = 10000;
	__Tcall_errno_assert(ret,
			__EVL(select)(efd + 1, &rfds, NULL, NULL, &tv));
	__Texpr_assert(ret == 0 && !FD_ISSET(efd, &rfds));

	arm_timer(efd, 1000000);
	FD_SET(efd, &rfds);
	__Tcall_errno_assert(ret,
			__EVL(select)(efd + 1, &rfds, NULL, NULL, NULL));
	__Texpr_assert(ret == 1 && FD_ISSET(efd, &rfds));
	__Tcall_errno_assert(len, __EVL(read)(efd, &ticks, sizeof(ticks)));
	__Texpr_assert(len == sizeof(ticks) && ticks == 1);

	/*
	 * A file which is readable should only be reported in the
	 * read set, though we wait for exceptions on it too.
	 */
	arm_timer(efd, 1000000);
	FD_SET(efd, &rfds);
	FD_ZERO(&xfds);
	FD_SET(efd, &xfds);
	__Tcall_errno_assert(ret,
			__EVL(select)(efd + 1, &rfds, NULL, &xfds, NULL));
	__Texpr_assert(ret == 1 && FD_ISSET(efd, &rfds) &&
		!FD_ISSET(efd, &xfds));
	__Tcall_errno_assert(len, __EVL(read)(efd, &ticks, sizeof(ticks)));

	/* select() rejects invalid arguments. Hopefully. */
	__Fcall_assert(ret, __EVL(select)(-1, NULL, NULL, NULL, NULL));
	__Texpr_assert(errno == EINVAL);
	FD_SET(efd, &rfds);
	tv.tv_sec = 0;
	tv.tv_usec = 1000000;
	__Fcall_assert(ret, __EVL(select)(efd + 1, &rfds, NULL, NULL, &tv));
	__Texpr_assert(errno == EINVAL);
	close(efd);

	/*
	 * Files the core does not manage should be handed over to the
	 * regular call.
	 */
	__Tcall_errno_assert(ret, pipe(pipefd));
	__Tcall_errno_assert(len, write(pipefd[1], "x", 1));
	FD_ZERO(&rfds);
	FD_SET(pipefd[0], &rfds);
	__Tcall_errno_assert(ret,
			__EVL(select)(pipefd[0] + 1, &rfds,
				NULL, NULL, NULL));
	__Texpr_assert(ret == 1 && FD_ISSET(pipefd[0], &rfds));
	close(pipefd[0]);
	close(pipefd[1]);

	return 0;
}
