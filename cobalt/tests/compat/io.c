/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/compat/unistd.h>
#include <cobalt/compat/sys/ioctl.h>
#include <cobalt/sys/timerfd.h>
#include "helpers.h"

int main(int argc, char *argv[])
{
	struct itimerspec its;
	int tfd, efd, ret, n;
	int pipefd[2];
	uint64_t ticks;
	ssize_t len;
	char c;

	__Tcall_assert(tfd, evl_attach_self("compat-io:%d", getpid()));

	__Tcall_errno_assert(efd, __EVL(timerfd_create)(CLOCK_MONOTONIC, 0));
	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = 1000000;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timerfd_settime)(efd, 0, &its, NULL));
	__Tcall_errno_assert(len, __EVL(read)(efd, &ticks, sizeof(ticks)));
	__Texpr_assert(len == sizeof(ticks) && ticks == 1);

	/* Unknown oob requests should not be forwarded to the in-band side. */
	__Fcall_assert(ret, __EVL(ioctl)(efd, FIONREAD, &n));
	__Texpr_assert(errno == ENOTTY);
	close(efd);

	/* Other files should be handed over to the regular calls. */
	__Tcall_errno_assert(ret, pipe(pipefd));
	__Tcall_errno_assert(len, __EVL(write)(pipefd[1], "x", 1));
	__Texpr_assert(len == 1);
	__Tcall_errno_assert(ret, __EVL(ioctl)(pipefd[0], FIONREAD, &n));
	__Texpr_assert(n == 1);
	__Tcall_errno_assert(len, __EVL(read)(pipefd[0], &c, 1));
	__Texpr_assert(len == 1 && c == 'x');
	close(pipefd[0]);
	close(pipefd[1]);

	return 0;
}
