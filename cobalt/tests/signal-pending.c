/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <signal.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/signal.h>
#include "helpers.h"

static void send_signal(int sig, int value)
{
	union sigval sv = { .sival_int = value };
	int ret;

	__Tcall_errno_assert(ret, __EVL(sigqueue)(getpid(), sig, sv));
}

static void receive_signal(int sig, int value)
{
	siginfo_t info;
	sigset_t set;
	int ret;

	sigfillset(&set);
	__Tcall_errno_assert(ret, __EVL(sigwaitinfo)(&set, &info));
	__Texpr_assert(ret == sig);
	__Texpr_assert(info.si_signo == sig);
	__Texpr_assert(info.si_code == SI_QUEUE);
	__Texpr_assert(info.si_value.sival_int == value);
}

int main(int argc, char *argv[])
{
	struct timespec timeout = { .tv_nsec = 10000000 };
	sigset_t set, pending;
	siginfo_t info;
	int tfd, ret;

	__Tcall_assert(tfd, evl_attach_self("signal-pending:%d", getpid()));

	__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(sigisemptyset(&pending));

	send_signal(SIGRTMIN + 1, 1);
	send_signal(SIGRTMIN, 1);
	send_signal(SIGUSR2, 1);
	send_signal(SIGRTMIN, 2);
	send_signal(SIGUSR1, 1);
	send_signal(SIGUSR1, 2);
	send_signal(SIGRTMIN, 3);
	send_signal(SIGUSR2, 2);

	__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(sigismember(&pending, SIGUSR1) == 1);
	__Texpr_assert(sigismember(&pending, SIGUSR2) == 1);
	__Texpr_assert(sigismember(&pending, SIGRTMIN) == 1);
	__Texpr_assert(sigismember(&pending, SIGRTMIN + 1) == 1);
	__Texpr_assert(sigismember(&pending, SIGTERM) == 0);
	__Texpr_assert(sigismember(&pending, SIGRTMIN + 2) == 0);

	/*
	 * Lower signal numbers should come first. Standard signals do
	 * not queue up, so the second SIGUSR1 and SIGUSR2 should be
	 * gone, merged into the first ones.
	 */
	receive_signal(SIGUSR1, 1);
	receive_signal(SIGUSR2, 1);
	receive_signal(SIGRTMIN, 1);

	__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(sigismember(&pending, SIGUSR1) == 0);
	__Texpr_assert(sigismember(&pending, SIGUSR2) == 0);
	__Texpr_assert(sigismember(&pending, SIGRTMIN) == 1);
	__Texpr_assert(sigismember(&pending, SIGRTMIN + 1) == 1);

	/*
	 * Real-time signals are expected to queue up instead, in
	 * sending order.
	 */
	receive_signal(SIGRTMIN, 2);
	receive_signal(SIGRTMIN, 3);
	receive_signal(SIGRTMIN + 1, 1);

	__Tcall_errno_assert(ret, __EVL(sigpending)(&pending));
	__Texpr_assert(sigisemptyset(&pending));

	sigfillset(&set);
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);

	return 0;
}
