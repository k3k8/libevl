/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <signal.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/signal.h>
#include "helpers.h"

int main(int argc, char *argv[])
{
	union sigval value = { .sival_int = 1 };
	struct timespec timeout;
	sigset_t set, pending;
	siginfo_t info;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("signal-timedwait:%d", getpid()));

	/*
	 * Unlike other timed calls, sigtimedwait() takes a delay, not a
	 * date, and should report a timeout as EAGAIN.
	 */
	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	timeout.tv_sec = 0;
	timeout.tv_nsec = 10000000;
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);

	__Tcall_errno_assert(ret, __EVL(sigqueue)(getpid(), SIGUSR1, value));
	__Tcall_errno_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(ret == SIGUSR1);
	__Texpr_assert(info.si_code == SI_QUEUE);
	__Texpr_assert(info.si_value.sival_int == 1);

	value.sival_int = 2;
	__Tcall_errno_assert(ret, __EVL(sigqueue)(getpid(), SIGUSR1, value));
	/* We still expect a zero delay to collect a pending signal. */
	timeout.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(ret == SIGUSR1);
	__Texpr_assert(info.si_value.sival_int == 2);

	/* The siginfo argument should be optional. */
	__Tcall_errno_assert(ret, __EVL(kill)(getpid(), SIGUSR1));
	__Tcall_errno_assert(ret, __EVL(sigtimedwait)(&set, NULL, &timeout));
	__Texpr_assert(ret == SIGUSR1);

	/* A signal outside the set should not end the wait, but stay pending. */
	__Tcall_errno_assert(ret, __EVL(kill)(getpid(), SIGUSR2));
	timeout.tv_nsec = 10000000;
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);
	__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(sigismember(&pending, SIGUSR2) == 1);
	sigemptyset(&set);
	sigaddset(&set, SIGUSR2);
	timeout.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(ret == SIGUSR2);
	__Texpr_assert(info.si_code == SI_USER);

	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);

	return 0;
}
