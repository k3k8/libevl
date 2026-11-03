/*
 * SPDX-License-Identifier: MIT
 */

#include <sys/types.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <evl/thread.h>
#include <cobalt/signal.h>
#include <cobalt/time.h>
#include "helpers.h"

#define PERIOD_NS	2000000
#define NR_TICKS	10

int main(int argc, char *argv[])
{
	struct timespec timeout = { .tv_sec = 1 };
	struct itimerspec its, oits;
	struct sigevent sev;
	siginfo_t info;
	timer_t timerid;
	int tfd, ret, ticks;
	sigset_t set;

	__Tcall_assert(tfd, evl_attach_self("timer-periodic:%d", getpid()));

	sigemptyset(&set);
	sigaddset(&set, SIGRTMIN);
	sev.sigev_notify = SIGEV_THREAD_ID;
	sev.sigev_signo = SIGRTMIN;
	sev.sigev_value.sival_int = 0xdead;
	sev.sigev_notify_thread_id = gettid();
	__Tcall_errno_assert(ret,
			__EVL(timer_create)(CLOCK_MONOTONIC, &sev, &timerid));

	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = PERIOD_NS;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = PERIOD_NS;
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, 0, &its, NULL));

	for (ticks = 0; ticks < NR_TICKS; ticks += info.si_overrun + 1) {
		__Tcall_errno_assert(ret,
				__EVL(sigtimedwait)(&set, &info, &timeout));
		__Texpr_assert(ret == SIGRTMIN);
		__Texpr_assert(info.si_code == SI_TIMER);
		__Texpr_assert(info.si_value.sival_int == 0xdead);
		__Texpr_assert(info.si_overrun >= 0);
	}

	__Tcall_errno_assert(ret, __EVL(timer_gettime)(timerid, &its));
	__Texpr_assert(its.it_interval.tv_sec == 0 &&
		its.it_interval.tv_nsec == PERIOD_NS);
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec > 0);

	its.it_value.tv_sec = 0;
	its.it_value.tv_nsec = 0;
	its.it_interval.tv_sec = 0;
	its.it_interval.tv_nsec = 0;
	__Tcall_errno_assert(ret, __EVL(timer_settime)(timerid, 0, &its, &oits));
	__Texpr_assert(oits.it_interval.tv_sec == 0 &&
		oits.it_interval.tv_nsec == PERIOD_NS);
	__Tcall_errno_assert(ret, __EVL(timer_gettime)(timerid, &its));
	__Texpr_assert(its.it_value.tv_sec == 0 && its.it_value.tv_nsec == 0);
	__Texpr_assert(its.it_interval.tv_sec == 0 &&
		its.it_interval.tv_nsec == 0);

	/* Drain the signals sent before disarming. */
	timeout.tv_sec = 0;
	timeout.tv_nsec = 0;
	while (__EVL(sigtimedwait)(&set, &info, &timeout) == SIGRTMIN)
		;
	__Texpr_assert(errno == EAGAIN);
	/* No expiry should follow once disarmed. */
	timeout.tv_nsec = 3 * PERIOD_NS;
	__Fcall_assert(ret, __EVL(sigtimedwait)(&set, &info, &timeout));
	__Texpr_assert(errno == EAGAIN);

	__Tcall_errno_assert(ret, __EVL(timer_delete)(timerid));

	return 0;
}
