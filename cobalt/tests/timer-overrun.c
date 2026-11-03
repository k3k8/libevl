/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <limits.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/signal.h>
#include <cobalt/time.h>
#include "helpers.h"

#define PERIOD_NS	1000000
#define WAIT_NS		20000000
#define MIN_OVERRUNS	10

static void arm_periodic(timer_t timerid)
{
	struct timespec delay = { .tv_nsec = WAIT_NS };
	struct itimerspec its;
	int ret;

	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = PERIOD_NS;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = PERIOD_NS;
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, 0, &its, NULL));
	/* Sleep through many periods to cause overruns. */
	__Tcall_errno_assert(ret, __EVL(nanosleep)(&delay, NULL));
}

int main(int argc, char *argv[])
{
	struct timespec timeout = { .tv_sec = 1 };
	struct itimerspec its;
	struct sigevent sev;
	siginfo_t info;
	timer_t timerid;
	int tfd, ret;
	sigset_t set;

	__Tcall_assert(tfd, evl_attach_self("timer-overrun:%d", getpid()));

	sigemptyset(&set);
	sigaddset(&set, SIGUSR2);
	sigaddset(&set, SIGALRM);

	sev.sigev_notify = SIGEV_NONE;
	__Tcall_errno_assert(ret,
			__EVL(timer_create)(CLOCK_MONOTONIC, &sev, &timerid));
	arm_periodic(timerid);
	/* Despite SIGEV_NONE, the overruns should still be counted. */
	__Tcall_errno_assert(ret, __EVL(timer_getoverrun)(timerid));
	__Texpr_assert(ret >= MIN_OVERRUNS);
	/* No signal should come though. */
	timeout.tv_sec = 0;
	timeout.tv_nsec = 3 * PERIOD_NS;
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);
	__Tcall_errno_assert(ret, __EVL(timer_delete)(timerid));

	sev.sigev_notify = SIGEV_SIGNAL;
	sev.sigev_signo = SIGUSR2;
	sev.sigev_value.sival_int = 7;
	__Tcall_errno_assert(ret,
			__EVL(timer_create)(CLOCK_MONOTONIC, &sev, &timerid));
	arm_periodic(timerid);
	/* The overrun count is expected to be available from the siginfo. */
	timeout.tv_sec = 1;
	timeout.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(ret == SIGUSR2);
	__Texpr_assert(info.si_code == SI_TIMER);
	__Texpr_assert(info.si_value.sival_int == 7);
	__Texpr_assert(info.si_overrun >= MIN_OVERRUNS);
	__Tcall_errno_assert(ret, __EVL(timer_delete)(timerid));

	/* A one-shot timer never overruns. */
	sev.sigev_notify = SIGEV_NONE;
	__Tcall_errno_assert(ret,
			__EVL(timer_create)(CLOCK_REALTIME, &sev, &timerid));
	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = PERIOD_NS;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, 0, &its, NULL));
	__Tcall_errno_assert(ret, __EVL(nanosleep)(&its.it_value, NULL));
	__Tcall_errno_assert(ret, __EVL(timer_getoverrun)(timerid));
	__Texpr_assert(ret == 0);

	__Fcall_assert(ret, __EVL(timer_settime)(timerid, 0x100, &its, NULL));
	__Texpr_assert(errno == EINVAL);
	its.it_value.tv_nsec = ONE_BILLION;
	__Fcall_assert(ret, __EVL(timer_settime)(timerid, 0, &its, NULL));
	__Texpr_assert(errno == EINVAL);
	its.it_value.tv_nsec = PERIOD_NS;
	its.it_interval.tv_nsec = -1;
	__Fcall_assert(ret, __EVL(timer_settime)(timerid, 0, &its, NULL));
	__Texpr_assert(errno == EINVAL);
	__Tcall_errno_assert(ret, __EVL(timer_delete)(timerid));

	__Fcall_assert(ret,
		__EVL(timer_create)((clockid_t)1000, &sev, &timerid));
	__Texpr_assert(errno == EINVAL);
	/* SIGEV_THREAD should not be accepted (unsupported). */
	sev.sigev_notify = SIGEV_THREAD;
	__Fcall_assert(ret,
		__EVL(timer_create)(CLOCK_MONOTONIC, &sev, &timerid));
	__Texpr_assert(errno == EINVAL);
	/* SIGEV_THREAD_ID should refer to a known (EVL) thread. */
	sev.sigev_notify = SIGEV_THREAD_ID;
	sev.sigev_signo = SIGUSR2;
	sev.sigev_notify_thread_id = INT_MAX;
	__Fcall_assert(ret,
		__EVL(timer_create)(CLOCK_MONOTONIC, &sev, &timerid));
	__Texpr_assert(errno == EINVAL);

	return 0;
}
